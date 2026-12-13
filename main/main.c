/**
 * @file main.c
 * @author Ali Asghar Bundookwalla (aliasgharab53@gmail.com)
 * @brief Reaction Time Tester application entry point
 * @version 1.0
 * @date 2026-12-13
 *
 * @copyright Copyright (c) 2026
 *
 * Completion of the 2025 Arduino sketch (kept in legacy/): the same
 * wiring and component-test behaviours, rebuilt in the flight
 * controller's ESP-IDF driver/task style with the planned
 * reaction-testing sequence implemented in game_logic.
 */

#include "freertos/FreeRTOS.h" // IWYU pragma: keep
#include "freertos/task.h"
#include "gpio_driver.h"
#include "i2c_driver.h"
#include "joystick_driver.h"
#include "led_ring_driver.h"
#include "lcd_driver.h"
#include "sound_driver.h"
#include "game_task.h"
#include "esp_log.h"
#include <stdlib.h>

static const char *TAG = "APP";

/**
 * @brief Create a task or stop startup if FreeRTOS cannot allocate it
 * @param task FreeRTOS task entry point
 * @param name Task name shown in diagnostics
 * @param stack_size Stack allocation in bytes
 * @param priority FreeRTOS scheduling priority
 * @return Handle of the created task
 */
static TaskHandle_t create_task(TaskFunction_t task, const char *name, uint32_t stack_size,
                                UBaseType_t priority)
{
    TaskHandle_t handle = NULL;
    if (xTaskCreate(task, name, stack_size, NULL, priority, &handle) != pdPASS) {
        ESP_LOGE(TAG, "Failed to create task %s", name);
        abort();
    }
    return handle;
}

/**
 * @brief Application entry point
 *
 * Initializes the I2C bus, joystick ADC, button, LED ring, sound, and
 * game state before creating tasks. The LCD is optional: if it does not
 * respond, the game still runs (same policy as the flight controller's
 * OLED). The game snapshot mailbox is seeded before the render tasks
 * start so the ring/LCD have a valid idle state to draw.
 * Task priorities keep the original sketch's ordering: joystick/game 3,
 * button/ring/sound 2, LCD 1 (the glass is the slowest device).
 */
void app_main(void)
{
    ESP_ERROR_CHECK(i2c_init());
    joystick_init();
    gpio_init();
    ESP_ERROR_CHECK(led_ring_init());
    ESP_ERROR_CHECK(sound_init());
    ESP_ERROR_CHECK(game_task_init());

    esp_err_t lcd_err = lcd_init();
    if (lcd_err != ESP_OK) {
        ESP_LOGW(TAG, "LCD unavailable; continuing without display: %s",
                 esp_err_to_name(lcd_err));
    }

    create_task(joystick_task, "joystick_task", 2048, 3);
    create_task(game_task, "game_task", 2048, 3);
    create_task(button_task, "button_task", 2048, 2);
    create_task(led_ring_task, "led_ring_task", 2048, 2);
    create_task(sound_task, "sound_task", 2048, 2);
    if (lcd_err == ESP_OK) {
        create_task(lcd_task, "lcd_task", 3072, 1);
    }
}
