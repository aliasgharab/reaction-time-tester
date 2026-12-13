/**
 * @file game_task.c
 * @author Ali Asghar Bundookwalla (aliasgharab53@gmail.com)
 * @brief Game task glue between the drivers and the hardware-free game_logic
 * @version 1.0
 * @date 2026-12-13
 *
 * @copyright Copyright (c) 2026
 *
 * This is the one place that knows about ESP-IDF specifics (esp_timer,
 * esp_random, sdkconfig, mailboxes, the sound queue); everything it
 * calls in game_logic.c is plain C and host-tested.
 */

#include "game_task.h"
#include "gpio_driver.h"
#include "joystick_driver.h"
#include "sound_driver.h"
#include "sdkconfig.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/task.h"
#include "freertos/queue.h"

/** @brief ESP_LOG tag for this module */
static const char *TAG = "GAME";

/** @brief Length-1 queue holding the newest game snapshot; written with xQueueOverwrite(). */
static QueueHandle_t game_mailbox;

/** @brief Sound cue for one game transition event */
static void cue_sound(game_event_t event, const game_t *game)
{
    switch (event) {
    case GAME_EVENT_STARTED:
        sound_play(660, 80);
        break;
    case GAME_EVENT_ROUND_START:
        sound_play(523, 60);
        break;
    case GAME_EVENT_STIMULUS:
        sound_play(880, 120);
        break;
    case GAME_EVENT_HIT:
        sound_play(1175, 90);
        sound_play(1568, 140);
        break;
    case GAME_EVENT_WRONG:
        sound_play(220, 250);
        break;
    case GAME_EVENT_TIMEOUT:
        sound_play(196, 300);
        break;
    case GAME_EVENT_FALSE_START:
        sound_play(165, 300);
        break;
    case GAME_EVENT_ABORTED:
        sound_play(440, 60);
        break;
    case GAME_EVENT_OVER:
        sound_play(660, 100);
        sound_play(880, 100);
        sound_play(1320, 200);
        ESP_LOGI(TAG, "Game over: hits %u/%u, avg %lu ms, best %lu ms", game->hits,
                 game->total_rounds, (unsigned long)game_average_ms(game),
                 (unsigned long)game->best_ms);
        break;
    case GAME_EVENT_NONE:
    default:
        break;
    }
}

esp_err_t game_task_init(void)
{
    game_mailbox = xQueueCreate(1, sizeof(game_t));
    if (game_mailbox == NULL) {
        return ESP_ERR_NO_MEM;
    }
    game_t initial;
    game_init(&initial);
    xQueueOverwrite(game_mailbox, &initial);
    return ESP_OK;
}

bool game_get_latest(game_t *game)
{
    return game != NULL && game_mailbox != NULL &&
           xQueuePeek(game_mailbox, game, 0) == pdTRUE;
}

void game_task(void *pvParameters)
{
    (void)pvParameters;
    game_t game;
    game_init(&game);
    uint32_t last_press_count = gpio_button_press_count();
    TickType_t last_wake = xTaskGetTickCount();

    for (;;) {
        joystick_data_t joy;
        int direction = -1;
        if (joystick_get_latest(&joy)) {
            int x = joy.vrx;
            int y = joy.vry;
#if CONFIG_REACTION_WOKWI_JOYSTICK_INVERT
            // Wokwi's joystick module reports the opposite raw direction
            // to the Freenove module: mirror both axes about the centre
            // so the same game_logic mapping behaves identically in sim.
            x = 2 * joy.center_vrx - joy.vrx;
            y = 2 * joy.center_vry - joy.vry;
#endif
            direction = reaction_direction(x, y, joy.center_vrx, joy.center_vry, GAME_DEADZONE_RAW);
        }

        uint32_t press_count = gpio_button_press_count();
        bool pressed = press_count != last_press_count;
        if (pressed) {
            last_press_count = press_count;
        }

        game_input_t input = {
            .now_ms = (uint32_t)(esp_timer_get_time() / 1000),
            .direction = direction,
            .button_pressed = pressed,
            .random_delay_ms = GAME_WAIT_MIN_MS + (esp_random() % GAME_WAIT_RANDOM_MS),
            .random_target = (int)(esp_random() % GAME_LED_COUNT),
        };

        game_event_t event = game_update(&game, &input);
        if (event != GAME_EVENT_NONE) {
            cue_sound(event, &game);
            if (event == GAME_EVENT_HIT) {
                ESP_LOGI(TAG, "Round %u hit %s in %lu ms", game.round,
                         game_direction_name(game.target_led), (unsigned long)game.reaction_ms);
            } else if (event == GAME_EVENT_STIMULUS) {
                ESP_LOGI(TAG, "Round %u target %s", game.round, game_direction_name(game.target_led));
            }
        }
        xQueueOverwrite(game_mailbox, &game);

        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(10));
    }
}
