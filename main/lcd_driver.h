/**
 * @file lcd_driver.h
 * @author Ali Asghar Bundookwalla (aliasgharab53@gmail.com)
 * @brief 16x2 I2C LCD (PCF8574/HD44780) driver and render task
 * @version 1.0
 * @date 2026-12-13
 *
 * @copyright Copyright (c) 2026
 *
 * Replaces the Arduino LiquidCrystal_I2C library (vendored copy kept in
 * legacy/) with a hand-written PCF8574 driver on the shared I2C bus, the
 * same split as the flight controller's SSD1306 display.c: this module
 * owns init plus a task that renders the latest game snapshot at 10 Hz,
 * rewriting the glass only when a line actually changes.
 */

#ifndef LCD_DRIVER_H
#define LCD_DRIVER_H

#include "esp_err.h"

/**
 * @brief PCF8574 backpack I2C address (original sketch: LiquidCrystal_I2C lcd(0x27, 16, 2))
 */
#define LCD_I2C_ADDRESS 0x27

/**
 * @brief Probe 0x27 and initialize the LCD1602 in 4-bit I2C mode
 * @return ESP_OK on success; an ESP-IDF error if no display responds or setup fails
 */
esp_err_t lcd_init(void);

/**
 * @brief LCD render task: draws the game snapshot, refreshed at 10 Hz
 *
 * Line 1/2 by phase: idle shows the title and live raw joystick counts
 * (the original sketch's component-test readout, kept for calibration);
 * waiting/stimulus prompt the player; result shows the outcome and the
 * measured milliseconds; game over shows average and best times.
 *
 * @param[in] pvParameters  Unused task parameter (pass NULL)
 */
void lcd_task(void *pvParameters);

#endif
