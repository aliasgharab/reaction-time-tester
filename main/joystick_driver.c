/**
 * @file joystick_driver.c
 * @author Ali Asghar Bundookwalla (aliasgharab53@gmail.com)
 * @brief Joystick driver - ADC init and sampling task
 * @version 1.0
 * @date 2026-12-13
 *
 * @copyright Copyright (c) 2026
 *
 */

#include "joystick_driver.h"
#include "esp_adc/adc_oneshot.h"
#include "freertos/FreeRTOS.h" // IWYU pragma: keep
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_log.h"

/** @brief ESP_LOG tag for this module */
static const char *TAG = "JOYSTICK";

/** @brief ADC1 unit handle used for all joystick reads */
static adc_oneshot_unit_handle_t adc1_handle;

/** @brief ADC channel mapped from JOYSTICK_VRX GPIO */
static adc_channel_t channel_vrx;

/** @brief ADC channel mapped from JOYSTICK_VRY GPIO */
static adc_channel_t channel_vry;

/** @brief Raw ADC readings captured at boot with the stick at rest */
static int center_vrx;
static int center_vry;

/** @brief Length-1 queue holding the newest reading; written with xQueueOverwrite(). */
static QueueHandle_t reading_mailbox;

/**
 * @brief Smooth analog read: average SAMPLE_COUNT raw reads (original sketch's smoothAnalogRead)
 * @param[in] channel  ADC channel to sample
 * @param[out] value  Averaged raw count
 * @return ESP_OK on success, or the ADC error from the first failing sample
 */
static esp_err_t smooth_read(adc_channel_t channel, int *value)
{
    int total = 0;
    for (int sample = 0; sample < SAMPLE_COUNT; sample++) {
        int raw = 0;
        esp_err_t err = adc_oneshot_read(adc1_handle, channel, &raw);
        if (err != ESP_OK) {
            return err;
        }
        total += raw;
    }
    *value = total / SAMPLE_COUNT;
    return ESP_OK;
}

//Quick reference: configures ADC1 oneshot channels, then captures the centre.
void joystick_init(void)
{
    //Create the ADC unit
    adc_oneshot_unit_init_cfg_t init_config =
    {
        .unit_id  = ADC_UNIT_1,          ///< Use ADC1
        .ulp_mode = ADC_ULP_MODE_DISABLE, ///< Main CPU controls ADC; ULP disabled
    };
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&init_config, &adc1_handle));

    //Config for adc channels
    adc_oneshot_chan_cfg_t config =
    {
        .bitwidth = ADC_BITWIDTH_DEFAULT, ///< Defaults to 12-bit resolution (0–4095)
        .atten    = ADC_ATTEN_DB_12,      ///< Full-scale input range 0–3.3 V
    };

    adc_unit_t adc_unit1;

    //Convert GPIO -> Channel
    ESP_ERROR_CHECK(adc_oneshot_io_to_channel(JOYSTICK_VRX, &adc_unit1, &channel_vrx));
    ESP_ERROR_CHECK(adc_oneshot_io_to_channel(JOYSTICK_VRY, &adc_unit1, &channel_vry));

    //Apply the attenuation and bitwidth config to both channels
    ESP_ERROR_CHECK(adc_oneshot_config_channel(adc1_handle, channel_vrx, &config));
    ESP_ERROR_CHECK(adc_oneshot_config_channel(adc1_handle, channel_vry, &config));

    reading_mailbox = xQueueCreate(1, sizeof(joystick_data_t));
    ESP_ERROR_CHECK(reading_mailbox == NULL ? ESP_ERR_NO_MEM : ESP_OK);

    // Assumes the stick is untouched at power-up, as in the flight controller.
    // This replaces the original sketch's hard-coded centre (1802/1890).
    joystick_data_t rest;
    ESP_ERROR_CHECK(joystick_read(&rest));
    center_vrx = rest.vrx;
    center_vry = rest.vry;
    ESP_LOGI(TAG, "Center captured: X %d raw, Y %d raw", center_vrx, center_vry);
}

esp_err_t joystick_read(joystick_data_t *data)
{
    if (data == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    esp_err_t err = smooth_read(channel_vrx, &data->vrx);
    if (err != ESP_OK) {
        return err;
    }
    err = smooth_read(channel_vry, &data->vry);
    if (err != ESP_OK) {
        return err;
    }

    data->center_vrx = center_vrx;
    data->center_vry = center_vry;
    return ESP_OK;
}

bool joystick_get_latest(joystick_data_t *data)
{
    return data != NULL && reading_mailbox != NULL &&
           xQueuePeek(reading_mailbox, data, 0) == pdTRUE;
}

void joystick_task(void *pvParameters)
{
    (void)pvParameters;
    joystick_data_t data;
    uint32_t sample_count = 0;
    TickType_t last_wake = xTaskGetTickCount();

    for (;;)
    {
        esp_err_t err = joystick_read(&data);
        if (err == ESP_OK) {
            xQueueOverwrite(reading_mailbox, &data);
            if (++sample_count >= 100) {
                ESP_LOGI(TAG, "X: %d raw (center %d), Y: %d raw (center %d)",
                         data.vrx, data.center_vrx, data.vry, data.center_vry);
                sample_count = 0;
            }
        } else {
            ESP_LOGW(TAG, "joystick_read failed: %s", esp_err_to_name(err));
        }

        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(10));
    }
}
