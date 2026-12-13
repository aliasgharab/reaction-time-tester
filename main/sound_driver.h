/**
 * @file sound_driver.h
 * @author Ali Asghar Bundookwalla (aliasgharab53@gmail.com)
 * @brief Buzzer/speaker tone driver (LEDC) and sound queue task
 * @version 1.0
 * @date 2026-12-13
 *
 * @copyright Copyright (c) 2026
 *
 * Completes the original sketch's planned "sound updating" task. Both
 * original sound outputs are driven with the same waveform from one
 * LEDC timer: the active buzzer on GPIO4 (BUZZER_PIN) and the speaker
 * on GPIO15 (SPEAKER_PIN), so the real wiring is unchanged and the
 * mess-around phase (which output, custom SD sound) is settled in
 * favour of simple synthesised tones. In Wokwi only the buzzer is
 * wired (GPIO4); the speaker pin is documented as spare there.
 */

#ifndef SOUND_DRIVER_H
#define SOUND_DRIVER_H

#include "esp_err.h"
#include <stdint.h>

/**
 * @brief Sound output pins (original sketch)
 */
#define BUZZER_PIN   4   ///< Active buzzer
#define SPEAKER_PIN  15  ///< Piezo speaker, driven alongside the buzzer

/**
 * @brief Initialize the LEDC timer/channels for both outputs, silent
 * @return ESP_OK on success, or the ledc configuration error
 */
esp_err_t sound_init(void);

/**
 * @brief Queue one tone for sound_task (non-blocking, drops when the queue is full)
 * @param[in] freq_hz  Tone frequency, 20..10000 Hz (outside this range is clamped)
 * @param[in] duration_ms  Tone length in milliseconds
 */
void sound_play(uint16_t freq_hz, uint32_t duration_ms);

/**
 * @brief Sound task: plays queued tones one at a time on both outputs
 * @param[in] pvParameters  Unused task parameter (pass NULL)
 */
void sound_task(void *pvParameters);

#endif
