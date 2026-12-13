/**
 * @file gpio_driver.h
 * @author Ali Asghar Bundookwalla (aliasgharab53@gmail.com)
 * @brief GPIO driver - start button pin, press counting, and API
 * @version 1.0
 * @date 2026-12-13
 *
 * @copyright Copyright (c) 2026
 *
 * One button only: the original sketch's INTERRUPT_PIN. In the sketch the
 * button ISR toggled the ring colour (cyan/magenta) as a component test;
 * in the completed game the same button starts a game, aborts one
 * mid-round, and dismisses game-over, so its press events are published
 * as a counter for game_task to consume edge-by-edge (flight-controller
 * mailbox style, instead of the sketch's ISR-shared globals).
 */

#ifndef GPIO_DRIVER_H
#define GPIO_DRIVER_H

#include <stdbool.h>
#include <stdint.h>

/** @brief Start/abort push-button, active-low (original sketch INTERRUPT_PIN) */
#define BUTTON 5

/**
 * @brief Initialize the button input, interrupt, and press mailbox
 *
 * Configures BUTTON with a pull-up and a falling-edge interrupt, installs
 * the ISR service, and creates the press counter mailbox. Call before
 * creating button_task.
 */
void gpio_init(void);

/**
 * @brief FreeRTOS task that debounces button interrupts into press counts
 *
 * Waits on the ISR queue like the flight controller's button_task and
 * applies a 200 ms debounce window, so one physical press publishes
 * exactly one count increment for gpio_button_press_count().
 *
 * @param[in] arg  Unused task parameter; pass NULL
 */
void button_task(void *arg);

/**
 * @brief Total debounced presses since boot (monotonic counter)
 *
 * game_task polls this and treats any increase since its last poll as one
 * button press. Single aligned word: atomic to read from another task.
 *
 * @return Press count so far
 */
uint32_t gpio_button_press_count(void);

#endif
