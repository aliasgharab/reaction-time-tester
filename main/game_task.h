/**
 * @file game_task.h
 * @author Ali Asghar Bundookwalla (aliasgharab53@gmail.com)
 * @brief Game task glue: polls inputs, ticks game_logic, publishes snapshots, cues sound
 * @version 1.0
 * @date 2026-12-13
 *
 * @copyright Copyright (c) 2026
 */

#ifndef GAME_TASK_H
#define GAME_TASK_H

#include "esp_err.h"
#include "freertos/FreeRTOS.h" // IWYU pragma: keep
#include "game_logic.h"
#include <stdbool.h>

/**
 * @brief Create the game snapshot mailbox and seed it with the idle state
 *
 * Must run before led_ring_task/lcd_task start, so their first render
 * already sees a valid snapshot.
 *
 * @return ESP_OK on success, or ESP_ERR_NO_MEM if the mailbox cannot be created
 */
esp_err_t game_task_init(void);

/**
 * @brief Copy the most recent game snapshot published by game_task
 *
 * @param[out] game  Latest published state
 * @return true if a snapshot has been published since boot
 */
bool game_get_latest(game_t *game);

/**
 * @brief Game loop task, polling every 10 ms
 *
 * Each tick: reads the joystick mailbox, maps raw counts to a direction
 * with game_logic's reaction_direction() (inverting both axes first in
 * Wokwi builds, see CONFIG_REACTION_WOKWI_JOYSTICK_INVERT), converts the
 * button press counter into a press edge, draws the random wait/target
 * candidates with esp_random(), ticks game_update(), publishes the new
 * snapshot for the ring/LCD tasks, and queues a sound cue on every
 * transition.
 *
 * @param[in] pvParameters  Unused task parameter (pass NULL)
 */
void game_task(void *pvParameters);

#endif
