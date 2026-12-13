/**
 * @file gpio_driver.c
 * @author Ali Asghar Bundookwalla (aliasgharab53@gmail.com)
 * @brief GPIO driver - start button interrupt, debounce task, press counter
 * @version 1.0
 * @date 2026-12-13
 *
 * @copyright Copyright (c) 2026
 *
 */

#include "gpio_driver.h"
#include "freertos/FreeRTOS.h" // IWYU pragma: keep
#include "freertos/task.h"
#include "freertos/queue.h"
#include "driver/gpio.h"
#include "esp_log.h"

/** @brief FreeRTOS queue used to pass button edges from the ISR to button_task */
static QueueHandle_t gpio_event_q = NULL;

/**
 * @brief Debounced press counter; written only by button_task
 *
 * Single aligned word, read atomically by game_task — the same
 * one-writer/volatile-reader pattern as the flight controller's
 * arming_state, so no mutex is needed.
 */
static volatile uint32_t press_count = 0;

/** @brief ESP_LOG tag for this module */
static const char *TAG = "GPIO";

/**
 * @brief Button ISR: posts the GPIO number to the event queue
 *
 * @note  Runs in IRAM; must not call any non-IRAM-safe functions.
 *
 * @param[in] arg  GPIO number passed at registration time (cast to void *)
 */
static void IRAM_ATTR handle_button(void *arg)
{
    uint32_t gpio_num = (uint32_t)(uintptr_t)arg;
    xQueueSendFromISR(gpio_event_q, &gpio_num, NULL);
}

void button_task(void *arg)
{
    (void)arg;
    TickType_t last_press = 0;
    uint32_t gpio_num;

    for (;;) {
        if (!xQueueReceive(gpio_event_q, &gpio_num, portMAX_DELAY)) {
            continue;
        }
        TickType_t now = xTaskGetTickCount();
        if (now - last_press <= pdMS_TO_TICKS(200)) {
            continue;  // bounce
        }
        last_press = now;

        press_count++;
        ESP_LOGI(TAG, "Button press #%lu", (unsigned long)press_count);
    }
}

uint32_t gpio_button_press_count(void)
{
    return press_count;
}

void gpio_init(void)
{
    gpio_event_q = xQueueCreate(10, sizeof(uint32_t));
    ESP_ERROR_CHECK(gpio_event_q == NULL ? ESP_ERR_NO_MEM : ESP_OK);

    gpio_config_t input_conf = {
        .pin_bit_mask = (1ULL << BUTTON),
        .mode         = GPIO_MODE_INPUT,
        .pull_up_en   = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_NEGEDGE,
    };
    ESP_ERROR_CHECK(gpio_config(&input_conf));

    ESP_ERROR_CHECK(gpio_install_isr_service(0));
    ESP_ERROR_CHECK(gpio_isr_handler_add(BUTTON, handle_button, (void *)(uintptr_t)BUTTON));
}
