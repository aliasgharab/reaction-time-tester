/**
 * @file i2c_driver.h
 * @author Ali Asghar Bundookwalla (aliasgharab53@gmail.com)
 * @brief I2C driver - bus init, shared-bus mutex, and API
 * @version 1.0
 * @date 2026-12-13
 *
 * @copyright Copyright (c) 2026
 *
 * Same pattern as the flight controller's i2c_driver: one bus object plus a
 * mutex, so any future device on the bus can share it safely.
 */

#ifndef I2C_DRIVER_H
#define I2C_DRIVER_H

#include "driver/i2c_master.h"
#include "freertos/FreeRTOS.h" // IWYU pragma: keep
#include <stdbool.h>

/**
 * @brief I2C pin assignments for the LCD backpack
 *
 * GPIO21/22 are the ESP32 Arduino Wire defaults the original sketch used
 * (LiquidCrystal_I2C talked to the default Wire bus), so the real wiring
 * does not change in the ESP-IDF port.
 */
#define LCD_SDA 21  ///< GPIO pin for SDA
#define LCD_SCL 22  ///< GPIO pin for SCL

/**
 * @brief Initialize the I2C master bus (I2C_NUM_0) and the shared-bus mutex
 *
 * @return ESP_OK on success, ESP_ERR_NO_MEM if mutex creation fails, or the bus-creation error
 */
esp_err_t i2c_init(void);

/**
 * @brief Get the shared I2C master bus handle
 *
 * Used by device drivers (LCD) to attach themselves via
 * i2c_master_bus_add_device().
 *
 * @return The bus handle created by i2c_init(), or NULL before successful initialization
 */
i2c_master_bus_handle_t i2c_get_bus_handle(void);

/**
 * @brief Take the shared I2C bus mutex
 *
 * Must be held around any transaction sequence so tasks cannot interleave
 * bytes on the bus.
 *
 * @param[in] timeout  Max ticks to wait for the mutex
 * @return true if the mutex was acquired
 */
bool i2c_lock(TickType_t timeout);

/**
 * @brief Release the shared I2C bus mutex
 *
 * Call only after a successful i2c_lock().
 */
void i2c_unlock(void);

#endif
