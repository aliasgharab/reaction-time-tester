/**
 * @file sound_driver.c
 * @author Ali Asghar Bundookwalla (aliasgharab53@gmail.com)
 * @brief Buzzer/speaker tone driver (LEDC) and sound queue task
 * @version 1.0
 * @date 2026-12-13
 *
 * @copyright Copyright (c) 2026
 *
 * One LEDC timer drives both outputs (channels 0 and 1) with the same
 * waveform: this finishes the original sketch's open question of
 * buzzer-vs-speaker by playing every tone on both. The timer frequency
 * is changed per tone while duty is 0, which the LEDC driver allows
 * without disturbing a tone already in flight (tones are serialised
 * through the queue anyway).
 */

#include "sound_driver.h"
#include "driver/ledc.h"
#include "esp_check.h"
#include "freertos/FreeRTOS.h" // IWYU pragma: keep
#include "freertos/task.h"
#include "freertos/queue.h"

/** @brief ESP_LOG tag for this module */
static const char *TAG = "SOUND";

/** @brief LEDC setup, mirroring motor.c: 10-bit duty on the low-speed timer */
#define SOUND_RESOLUTION LEDC_TIMER_10_BIT
#define SOUND_DUTY_MAX ((1U << SOUND_RESOLUTION) - 1)
#define SOUND_ON_DUTY (SOUND_DUTY_MAX / 2U)
#define SOUND_FREQ_MIN 20U
#define SOUND_FREQ_MAX 10000U
#define SOUND_GAP_MS 10

/** @brief One queued tone */
typedef struct {
    uint16_t freq_hz;
    uint32_t duration_ms;
} sound_request_t;

/** @brief Tone queue filled by sound_play(), drained by sound_task */
static QueueHandle_t sound_queue;

esp_err_t sound_init(void)
{
    ledc_timer_config_t timer_conf = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .duty_resolution = SOUND_RESOLUTION,
        .timer_num = LEDC_TIMER_0,
        .freq_hz = 2000,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ESP_RETURN_ON_ERROR(ledc_timer_config(&timer_conf), TAG, "ledc timer");

    ledc_channel_config_t buzzer_conf = {
        .gpio_num = BUZZER_PIN,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = LEDC_CHANNEL_0,
        .timer_sel = LEDC_TIMER_0,
        .duty = 0,
    };
    ESP_RETURN_ON_ERROR(ledc_channel_config(&buzzer_conf), TAG, "buzzer channel");

    ledc_channel_config_t speaker_conf = {
        .gpio_num = SPEAKER_PIN,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = LEDC_CHANNEL_1,
        .timer_sel = LEDC_TIMER_0,
        .duty = 0,
    };
    ESP_RETURN_ON_ERROR(ledc_channel_config(&speaker_conf), TAG, "speaker channel");

    sound_queue = xQueueCreate(8, sizeof(sound_request_t));
    return sound_queue == NULL ? ESP_ERR_NO_MEM : ESP_OK;
}

void sound_play(uint16_t freq_hz, uint32_t duration_ms)
{
    if (sound_queue == NULL) {
        return;
    }
    if (freq_hz < SOUND_FREQ_MIN) {
        freq_hz = SOUND_FREQ_MIN;
    } else if (freq_hz > SOUND_FREQ_MAX) {
        freq_hz = SOUND_FREQ_MAX;
    }
    sound_request_t request = {.freq_hz = freq_hz, .duration_ms = duration_ms};
    // Non-blocking on purpose: a dropped cue must never stall the game loop.
    xQueueSend(sound_queue, &request, 0);
}

/** @brief Play one tone on both outputs, blocking the sound task only */
static void play_tone(const sound_request_t *request)
{
    ledc_set_freq(LEDC_LOW_SPEED_MODE, LEDC_TIMER_0, request->freq_hz);
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, SOUND_ON_DUTY);
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_1, SOUND_ON_DUTY);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_1);

    vTaskDelay(pdMS_TO_TICKS(request->duration_ms));

    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, 0);
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_1, 0);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_1);
    vTaskDelay(pdMS_TO_TICKS(SOUND_GAP_MS));
}

void sound_task(void *pvParameters)
{
    (void)pvParameters;
    sound_request_t request;

    for (;;) {
        if (xQueueReceive(sound_queue, &request, portMAX_DELAY) == pdTRUE) {
            play_tone(&request);
        }
    }
}
