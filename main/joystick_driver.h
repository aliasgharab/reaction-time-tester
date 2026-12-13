/**
 * @file joystick_driver.h
 * @author Ali Asghar Bundookwalla (aliasgharab53@gmail.com)
 * @brief Joystick driver - pin assignments, data types, and API
 * @version 1.0
 * @date 2026-12-13
 *
 * @copyright Copyright (c) 2026
 *
 * Adapted from the flight controller's joystick_driver (ADC1 oneshot,
 * 10-sample averaging, boot-time centre capture, length-1 mailbox), minus
 * the switch reading: the original reaction sketch's joystick switch was
 * never wired (its INTERRUPT_PIN is the separate start button in
 * gpio_driver), so this driver reads the two axes only.
 */

#ifndef JOYSTICK_DRIVER_H
#define JOYSTICK_DRIVER_H

#include <stdbool.h>
#include "esp_err.h"

/**
 * @brief GPIO pin assignments for joystick axes (original sketch pins)
 *
 * GPIO36/39 are input-only ADC1 pins (VP/VN on the devkit), exactly as
 * wired in the real prototype: VRX_PIN 39 / VRY_PIN 36 in the Arduino
 * sketch, crossed by the module's own keying.
 */
#define JOYSTICK_VRX 39  ///< GPIO pin for X-axis analog output
#define JOYSTICK_VRY 36  ///< GPIO pin for Y-axis analog output

/**
 * @brief Number of ADC samples averaged per joystick reading
 *
 * Matches the original sketch's SAMPLE_COUNT and smoothAnalogRead().
 */
#define SAMPLE_COUNT 10

/**
 * @brief Averaged joystick ADC readings and the boot-time centre they are judged against
 */
typedef struct {
    int  vrx;        ///< X-axis averaged ADC raw value
    int  vry;        ///< Y-axis averaged ADC raw value
    int  center_vrx; ///< X raw captured at boot with the stick at rest
    int  center_vry; ///< Y raw captured at boot with the stick at rest
} joystick_data_t;

/**
 * @brief Initialize ADC1 for the joystick axes and the sample mailbox
 *
 * Configures ADC1 in oneshot mode for VRX and VRY, then captures the
 * centre from a first averaged reading. The stick must be centred at
 * boot: that reading becomes the zero point for direction mapping.
 * (The original sketch hard-coded its measured centre, 1802/1890; the
 * boot capture replaces the constants and self-calibrates each board.)
 */
void joystick_init(void);

/**
 * @brief Read and average the joystick axes
 *
 * @param[out] data  Averaged raw samples; center fields are filled from the boot capture
 * @return ESP_OK on success, ESP_ERR_INVALID_ARG for NULL, or an ADC error
 */
esp_err_t joystick_read(joystick_data_t *data);

/**
 * @brief Copy the most recent reading published by joystick_task
 *
 * Non-blocking mailbox read, the same pattern as the flight controller.
 *
 * @param[out] data  Latest published reading
 * @return true if a reading has been published since boot
 */
bool joystick_get_latest(joystick_data_t *data);

/**
 * @brief FreeRTOS task that samples the joystick every 10 ms
 *
 * Publishes each reading for joystick_get_latest(), replacing the
 * original sketch's TaskJoystick (same 10 ms cadence) and its
 * semaphore-protected globals with a mailbox.
 *
 * @param[in] pvParameters  Unused task parameter (pass NULL)
 */
void joystick_task(void *pvParameters);

#endif
