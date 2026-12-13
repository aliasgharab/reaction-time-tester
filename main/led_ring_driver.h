/**
 * @file led_ring_driver.h
 * @author Ali Asghar Bundookwalla (aliasgharab53@gmail.com)
 * @brief WS2812 LED ring driver and render task
 * @version 1.0
 * @date 2026-12-13
 *
 * @copyright Copyright (c) 2026
 *
 * The ring is driven with the espressif/led_strip component over RMT (the
 * same component the blink project uses) instead of the Freenove Arduino
 * library. Pin, pixel count, GRB order, and the cyan/magenta stimulus
 * colours all carry over from the original sketch.
 */

#ifndef LED_RING_DRIVER_H
#define LED_RING_DRIVER_H

#include "esp_err.h"

/**
 * @brief WS2812 pin assignments for the ring
 */
#define LED_RING_PIN   2  ///< GPIO pin for ring DIN (original sketch LED_PIN)
#define LED_RING_COUNT 8  ///< LEDs in the ring (original sketch LED_COUNT)

/**
 * @brief Initialize the LED strip on the RMT backend, all pixels dark
 *
 * Brightness is applied by scaling colours in this driver (the Arduino
 * Freenove library's setBrightness(10) equivalent), because the IDF
 * led_strip component has no brightness call.
 *
 * @return ESP_OK on success, or the led_strip creation error
 */
esp_err_t led_ring_init(void);

/**
 * @brief FreeRTOS task that renders the latest game snapshot to the ring at 50 Hz
 *
 * Rendering rules: idle shows a rotating chase; waiting is dark by design
 * (the player must not anticipate the light); stimulus lights the target
 * cyan; a hit flashes the target green; a wrong push or false start
 * flashes the pushed direction magenta; a timeout flashes the whole ring
 * magenta; game over lights the whole ring green (at least half the
 * rounds hit) or magenta (fewer).
 *
 * @param[in] pvParameters  Unused task parameter (pass NULL)
 */
void led_ring_task(void *pvParameters);

#endif
