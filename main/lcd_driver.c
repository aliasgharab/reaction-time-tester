/**
 * @file lcd_driver.c
 * @author Ali Asghar Bundookwalla (aliasgharab53@gmail.com)
 * @brief 16x2 I2C LCD driver (PCF8574 backpack) and render task
 * @version 1.0
 * @date 2026-12-13
 *
 * @copyright Copyright (c) 2026
 *
 * PCF8574 bit map of a standard I2C backpack: P0=RS, P1=RW (tied low),
 * P2=E, P3=backlight, P4..P7=D4..D7. The HD44780 is spoken to in 4-bit
 * mode; each nibble is pulsed with E strobed by esp_rom_delay_us because
 * the whole bus transaction is slower than the enable pulse needs.
 */

#include "lcd_driver.h"
#include "driver/i2c_master.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "freertos/FreeRTOS.h" // IWYU pragma: keep
#include "freertos/task.h"
#include "game_logic.h"
#include "game_task.h"
#include "i2c_driver.h"
#include "joystick_driver.h"
#include <stdio.h>
#include <string.h>

/** @brief PCF8574 output bits */
#define EXP_RS 0x01U
#define EXP_E  0x04U
#define EXP_BL 0x08U

/** @brief HD44780 commands/flavours used here */
#define LCD_CMD_CLEAR     0x01U
#define LCD_CMD_4BIT_2LINES 0x28U
#define LCD_CMD_DISPLAY_ON  0x0CU
#define LCD_CMD_ENTRY_INC   0x06U
#define LCD_CMD_LINE1_HOME  0x80U
#define LCD_CMD_LINE2_HOME  0xC0U

/** @brief ESP_LOG tag for this module */
static const char *TAG = "LCD";
static i2c_master_dev_handle_t lcd_handle;

/**
 * @brief Write one byte to the PCF8574 backpack, holding the bus mutex
 * @param[in] data  Expander byte (nibble in D4..D7 plus RS/E/BL bits)
 * @return ESP_OK on success, or the I2C error
 */
static esp_err_t expander_write(uint8_t data)
{
    if (!i2c_lock(portMAX_DELAY)) {
        return ESP_ERR_TIMEOUT;
    }
    esp_err_t err = i2c_master_transmit(lcd_handle, &data, 1, 100);
    i2c_unlock();
    return err;
}

/**
 * @brief Send one nibble with the E strobe (RS selects command vs data)
 * @param[in] nibble  Low four bits to place on D4..D7
 * @param[in] rs      EXP_RS for character data, 0 for a command
 */
static void send_nibble(uint8_t nibble, uint8_t rs)
{
    uint8_t base = (uint8_t)(((nibble & 0x0FU) << 4) | rs | EXP_BL);
    expander_write((uint8_t)(base | EXP_E));
    esp_rom_delay_us(1000);
    expander_write(base);
    esp_rom_delay_us(50);
}

/** @brief Send a full HD44780 command byte as two nibbles */
static void lcd_command(uint8_t cmd)
{
    send_nibble((uint8_t)(cmd >> 4), 0);
    send_nibble((uint8_t)(cmd & 0x0FU), 0);
}

/** @brief Send one character byte as two nibbles */
static void lcd_character(uint8_t ch)
{
    send_nibble((uint8_t)(ch >> 4), EXP_RS);
    send_nibble((uint8_t)(ch & 0x0FU), EXP_RS);
}

/** @brief Write a padded 16-character line at a DDRAM home address */
static void lcd_write_line(uint8_t home_cmd, const char *line)
{
    lcd_command(home_cmd);
    for (int i = 0; i < 16; i++) {
        lcd_character((uint8_t)line[i]);
    }
}

/** @brief Pad/truncate a formatted string into a blank 16-char line in place */
static void pad_line(char *line)
{
    size_t len = strlen(line);
    while (len < 16) {
        line[len++] = ' ';
    }
    line[16] = '\0';
}

esp_err_t lcd_init(void)
{
    i2c_device_config_t dev_conf = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = LCD_I2C_ADDRESS,
        .scl_speed_hz = 100000,
        .flags.disable_ack_check = false,
    };
    esp_err_t err = i2c_master_bus_add_device(i2c_get_bus_handle(), &dev_conf, &lcd_handle);
    if (err != ESP_OK) {
        return err;
    }

    // Probe first: app_main continues without the LCD if nothing answers,
    // the same optional-display policy as the flight controller's OLED.
    if (!i2c_lock(portMAX_DELAY)) {
        return ESP_ERR_TIMEOUT;
    }
    err = i2c_master_probe(i2c_get_bus_handle(), LCD_I2C_ADDRESS, 100);
    i2c_unlock();
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "No LCD at 0x%02X: %s", LCD_I2C_ADDRESS, esp_err_to_name(err));
        return err;
    }

    // HD44780 4-bit entry sequence (datasheet table): 0x3 three times, then 0x2.
    esp_rom_delay_us(50000);
    send_nibble(0x03, 0);
    esp_rom_delay_us(5000);
    send_nibble(0x03, 0);
    esp_rom_delay_us(1000);
    send_nibble(0x03, 0);
    esp_rom_delay_us(1000);
    send_nibble(0x02, 0);
    esp_rom_delay_us(1000);

    lcd_command(LCD_CMD_4BIT_2LINES);
    lcd_command(LCD_CMD_DISPLAY_ON);
    lcd_command(LCD_CMD_CLEAR);
    esp_rom_delay_us(2000);
    lcd_command(LCD_CMD_ENTRY_INC);

    lcd_write_line(LCD_CMD_LINE1_HOME, "REACTION TESTER ");
    lcd_write_line(LCD_CMD_LINE2_HOME, "PRESS BUTTON    ");
    ESP_LOGI(TAG, "LCD ready at 0x%02X", LCD_I2C_ADDRESS);
    return ESP_OK;
}

/**
 * @brief Format the two display lines for one game snapshot
 * @param[in] game  Latest game snapshot
 * @param[in] joy  Latest joystick reading (idle raw-count readout only)
 * @param[out] line1  17-byte buffer, filled with a padded 16-char line
 * @param[out] line2  17-byte buffer, filled with a padded 16-char line
 */
static void format_lines(const game_t *game, const joystick_data_t *joy, char *line1, char *line2)
{
    switch (game->phase) {
    case GAME_IDLE:
        snprintf(line1, 17, "REACTION TESTER");
        if (joy != NULL) {
            snprintf(line2, 17, "X%4d Y%4d", joy->vrx, joy->vry);
        } else {
            snprintf(line2, 17, "PRESS BUTTON");
        }
        break;
    case GAME_WAITING:
        snprintf(line1, 17, "ROUND %u/%u", game->round, game->total_rounds);
        snprintf(line2, 17, "WAIT FOR LIGHT..");
        break;
    case GAME_STIMULUS:
        snprintf(line1, 17, "ROUND %u/%u", game->round, game->total_rounds);
        snprintf(line2, 17, "MATCH THE LED!!");
        break;
    case GAME_RESULT:
        switch (game->outcome) {
        case GAME_OUTCOME_HIT:
            snprintf(line1, 17, "HIT %lu MS", (unsigned long)game->reaction_ms);
            snprintf(line2, 17, "ROUND %u/%u", game->round, game->total_rounds);
            break;
        case GAME_OUTCOME_WRONG:
            snprintf(line1, 17, "WRONG WAY!");
            snprintf(line2, 17, "TARGET: %s", game_direction_name(game->target_led));
            break;
        case GAME_OUTCOME_TIMEOUT:
            snprintf(line1, 17, "TOO SLOW!");
            snprintf(line2, 17, "TARGET: %s", game_direction_name(game->target_led));
            break;
        case GAME_OUTCOME_FALSE_START:
        default:
            snprintf(line1, 17, "FALSE START!");
            snprintf(line2, 17, "WAIT FOR LIGHT");
            break;
        }
        break;
    case GAME_OVER:
        if (game->hits == 0) {
            snprintf(line1, 17, "NO HITS!");
            snprintf(line2, 17, "0/%u PRESS BTN", game->total_rounds);
        } else {
            snprintf(line1, 17, "AVG %lu MS", (unsigned long)game_average_ms(game));
            snprintf(line2, 17, "BEST %lums %u/%u", (unsigned long)game->best_ms, game->hits,
                     game->total_rounds);
        }
        break;
    }
    pad_line(line1);
    pad_line(line2);
}

void lcd_task(void *pvParameters)
{
    (void)pvParameters;
    char last1[17] = "";
    char last2[17] = "";
    game_t game;
    joystick_data_t joy;

    for (;;) {
        if (game_get_latest(&game)) {
            const joystick_data_t *joy_ptr = joystick_get_latest(&joy) ? &joy : NULL;
            char line1[17];
            char line2[17];
            format_lines(&game, joy_ptr, line1, line2);
            // The glass is slow (four I2C writes per character), so only
            // rewrite lines whose text actually changed.
            if (strcmp(line1, last1) != 0) {
                lcd_write_line(LCD_CMD_LINE1_HOME, line1);
                strcpy(last1, line1);
            }
            if (strcmp(line2, last2) != 0) {
                lcd_write_line(LCD_CMD_LINE2_HOME, line2);
                strcpy(last2, line2);
            }
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
