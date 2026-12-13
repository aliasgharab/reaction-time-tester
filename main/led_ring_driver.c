/**
 * @file led_ring_driver.c
 * @author Ali Asghar Bundookwalla (aliasgharab53@gmail.com)
 * @brief WS2812 LED ring driver (led_strip/RMT) and render task
 * @version 1.0
 * @date 2026-12-13
 *
 * @copyright Copyright (c) 2026
 *
 */

#include "led_ring_driver.h"
#include "game_logic.h"
#include "game_task.h"
#include "led_strip.h"
#include "freertos/FreeRTOS.h" // IWYU pragma: keep
#include "freertos/task.h"
#include "esp_check.h"
#include "esp_timer.h"

/** @brief ESP_LOG tag for this module */
static const char *TAG = "LEDRING";

/** @brief Colour scale numerator over 255 (dim like the sketch's setBrightness(10), less harsh in sim) */
#define BRIGHTNESS_SCALE 64

/** @brief Stimulus colour from the original sketch */
#define COLOR_CYAN_R 0
#define COLOR_CYAN_G 255
#define COLOR_CYAN_B 255
/** @brief Wrong-answer colour from the original sketch */
#define COLOR_MAGENTA_R 255
#define COLOR_MAGENTA_G 0
#define COLOR_MAGENTA_B 255
/** @brief Hit / winning colour */
#define COLOR_GREEN_R 0
#define COLOR_GREEN_G 255
#define COLOR_GREEN_B 0

/** @brief Idle chase advances one LED every this many ms */
#define CHASE_STEP_MS 200

static led_strip_handle_t strip;

/** @brief Scale one 0..255 colour channel down to ring brightness */
static uint8_t scale(uint8_t value)
{
    return (uint8_t)(((uint16_t)value * BRIGHTNESS_SCALE) / 255U);
}

/**
 * @brief Light one pixel (bounds-checked, scaled), others untouched
 * @param[in] index  Pixel 0..LED_RING_COUNT-1
 */
static void set_pixel_scaled(int index, uint8_t r, uint8_t g, uint8_t b)
{
    if (index < 0 || index >= LED_RING_COUNT) {
        return;
    }
    led_strip_set_pixel(strip, index, scale(r), scale(g), scale(b));
}

esp_err_t led_ring_init(void)
{
    led_strip_config_t strip_config = {
        .strip_gpio_num = LED_RING_PIN,
        .max_leds = LED_RING_COUNT,
    };
    led_strip_rmt_config_t rmt_config = {
        .resolution_hz = 10 * 1000 * 1000, // 10MHz
        .flags.with_dma = false,
    };
    ESP_RETURN_ON_ERROR(led_strip_new_rmt_device(&strip_config, &rmt_config, &strip), TAG, "create strip");
    return led_strip_clear(strip);
}

void led_ring_task(void *pvParameters)
{
    (void)pvParameters;
    game_t game;

    for (;;) {
        if (game_get_latest(&game)) {
            led_strip_clear(strip);
            switch (game.phase) {
            case GAME_IDLE: {
                int index = (int)((esp_timer_get_time() / (CHASE_STEP_MS * 1000LL)) % LED_RING_COUNT);
                set_pixel_scaled(index, COLOR_CYAN_R, COLOR_CYAN_G, COLOR_CYAN_B);
                break;
            }
            case GAME_WAITING:
                break;  // Dark on purpose: no early cue before the stimulus.
            case GAME_STIMULUS:
                set_pixel_scaled(game.target_led, COLOR_CYAN_R, COLOR_CYAN_G, COLOR_CYAN_B);
                break;
            case GAME_RESULT:
                if (game.outcome == GAME_OUTCOME_HIT) {
                    set_pixel_scaled(game.target_led, COLOR_GREEN_R, COLOR_GREEN_G, COLOR_GREEN_B);
                } else if (game.player_led >= 0) {
                    set_pixel_scaled(game.player_led, COLOR_MAGENTA_R, COLOR_MAGENTA_G, COLOR_MAGENTA_B);
                } else {
                    // Timeout: nothing was pushed, so flash the whole ring.
                    for (int i = 0; i < LED_RING_COUNT; i++) {
                        set_pixel_scaled(i, COLOR_MAGENTA_R, COLOR_MAGENTA_G, COLOR_MAGENTA_B);
                    }
                }
                break;
            case GAME_OVER: {
                bool winning = game.hits * 2 >= game.total_rounds;
                for (int i = 0; i < LED_RING_COUNT; i++) {
                    if (winning) {
                        set_pixel_scaled(i, COLOR_GREEN_R, COLOR_GREEN_G, COLOR_GREEN_B);
                    } else {
                        set_pixel_scaled(i, COLOR_MAGENTA_R, COLOR_MAGENTA_G, COLOR_MAGENTA_B);
                    }
                }
                break;
            }
            }
            led_strip_refresh(strip);
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}
