/**
 * @file game_logic.h
 * @author Ali Asghar Bundookwalla (aliasgharab53@gmail.com)
 * @brief Reaction-game rules: joystick direction mapping and the game state machine
 * @version 1.0
 * @date 2026-12-13
 *
 * @copyright Copyright (c) 2026
 *
 * This header is hardware-free on purpose (the same split as the flight
 * controller's flight_math.c): every rule of the game lives here and is
 * exercised by the host tests in tests/, while the drivers in this folder
 * only move joystick readings in and LED/LCD/sound output out.
 *
 * Game flow, one round at a time (GAME_TOTAL_ROUNDS rounds per game):
 *   IDLE      -- button --> WAITING   scores reset, random wait starts
 *   WAITING   -- wait expires --> STIMULUS   a random ring LED lights
 *   STIMULUS  -- joystick pushed to the lit LED's direction --> RESULT (hit, timed)
 *   STIMULUS  -- joystick pushed any other way --> RESULT (wrong)
 *   STIMULUS  -- GAME_RESPONSE_TIMEOUT_MS with no push --> RESULT (too slow)
 *   WAITING   -- joystick pushed before the light --> RESULT (false start)
 *   RESULT    -- hold expires --> WAITING (next round) or GAME_OVER after the last round
 *   any phase -- button --> IDLE      (abort; button in GAME_OVER just returns to IDLE)
 */

#ifndef GAME_LOGIC_H
#define GAME_LOGIC_H

#include <stdbool.h>
#include <stdint.h>

/** @brief Rounds in one game */
#define GAME_TOTAL_ROUNDS 10
/** @brief Shortest random wait before the LED lights, ms */
#define GAME_WAIT_MIN_MS 800
/** @brief Random wait is drawn from [GAME_WAIT_MIN_MS, GAME_WAIT_MIN_MS + GAME_WAIT_RANDOM_MS) */
#define GAME_WAIT_RANDOM_MS 1700
/** @brief How long the player has to match the lit LED before the round times out, ms */
#define GAME_RESPONSE_TIMEOUT_MS 2000
/** @brief How long the round result stays on the ring/LCD before the next round, ms */
#define GAME_RESULT_HOLD_MS 1800
/** @brief Raw ADC counts from stick centre that count as "pushed that way" (original sketch DEADZONE) */
#define GAME_DEADZONE_RAW 100
/** @brief Number of LEDs in the ring */
#define GAME_LED_COUNT 8

/** @brief Ring positions, matching the original sketch's getLED() numbering */
typedef enum {
    LED_NORTH = 0,     ///< Joystick up
    LED_NORTH_EAST,    ///< Joystick up-right
    LED_EAST,          ///< Joystick right
    LED_SOUTH_EAST,    ///< Joystick down-right
    LED_SOUTH,         ///< Joystick down
    LED_SOUTH_WEST,    ///< Joystick down-left
    LED_WEST,          ///< Joystick left
    LED_NORTH_WEST,    ///< Joystick up-left
} reaction_led_t;

/** @brief Phases of the game state machine */
typedef enum {
    GAME_IDLE,      ///< Attract mode: ring chase, waiting for the button
    GAME_WAITING,   ///< Round armed: ring dark, random wait running
    GAME_STIMULUS,  ///< Target LED lit: reaction clock running
    GAME_RESULT,    ///< Outcome shown on ring/LCD for GAME_RESULT_HOLD_MS
    GAME_OVER,     ///< All rounds played: average/best on the LCD
} game_phase_t;

/** @brief How the last completed round ended */
typedef enum {
    GAME_OUTCOME_NONE,
    GAME_OUTCOME_HIT,
    GAME_OUTCOME_WRONG,
    GAME_OUTCOME_TIMEOUT,
    GAME_OUTCOME_FALSE_START,
} game_outcome_t;

/** @brief Transition events from game_update(), for sound cues in game_task */
typedef enum {
    GAME_EVENT_NONE,
    GAME_EVENT_STARTED,      ///< Button started a new game
    GAME_EVENT_ROUND_START,  ///< A later round armed (after a result hold)
    GAME_EVENT_STIMULUS,     ///< Target LED just lit
    GAME_EVENT_HIT,          ///< Player matched the target in time
    GAME_EVENT_WRONG,        ///< Player pushed the wrong way
    GAME_EVENT_TIMEOUT,      ///< No push inside the response window
    GAME_EVENT_FALSE_START,  ///< Push before the LED lit
    GAME_EVENT_ABORTED,      ///< Button aborted back to idle mid-game
    GAME_EVENT_OVER,         ///< Last round finished: game over
} game_event_t;

/** @brief Complete game state; also the snapshot the LED/LCD tasks render */
typedef struct {
    game_phase_t phase;        ///< Current phase
    game_outcome_t outcome;    ///< Outcome of the last round (NONE while it runs)
    uint8_t round;             ///< Current round, 1..GAME_TOTAL_ROUNDS (0 in idle)
    uint8_t total_rounds;      ///< Rounds per game (GAME_TOTAL_ROUNDS)
    int target_led;            ///< Lit LED index while in stimulus, else -1
    int player_led;            ///< Direction the player pushed (-1 = none yet)
    uint32_t reaction_ms;      ///< Measured reaction time for a hit, 0 otherwise
    uint32_t phase_started_ms; ///< Tick (ms) when the current phase began
    uint32_t phase_duration_ms;///< Tick budget of WAITING (random) or RESULT (fixed)
    uint8_t hits;              ///< Successful matches this game
    uint8_t misses;            ///< Wrong + timeout + false-start rounds
    uint32_t total_hit_ms;     ///< Sum of hit reaction times, for the average
    uint32_t best_ms;          ///< Fastest hit, 0 while no hit has landed
} game_t;

/** @brief One poll of the game inputs, supplied by game_task each tick */
typedef struct {
    uint32_t now_ms;          ///< Monotonic millisecond clock (esp_timer on hardware)
    int direction;            ///< reaction_direction() result: -1 centred, else 0..7
    bool button_pressed;      ///< Debounced button press since the last poll
    uint32_t random_delay_ms; ///< Candidate wait, consumed only when a round arms
    int random_target;        ///< Candidate target LED, consumed only when the wait expires
} game_input_t;

/**
 * @brief Map averaged joystick ADC readings to a ring LED (ported from the original sketch's getLED)
 * @param[in] x  Averaged X raw count (0..4095-ish)
 * @param[in] y  Averaged Y raw count
 * @param[in] center_x  Boot-captured centred X count
 * @param[in] center_y  Boot-captured centred Y count
 * @param[in] deadzone  Counts from centre that still count as centred
 * @return LED index 0..7, or -1 when the stick is inside the deadzone on both axes
 *
 * Convention follows the original sketch for the Freenove module on real
 * hardware: raw X rising past centre means pushed right, raw Y rising past
 * centre means pushed down. Simulator builds invert both axes in
 * game_task (see CONFIG_REACTION_WOKWI_JOYSTICK_INVERT).
 */
int reaction_direction(int x, int y, int center_x, int center_y, int deadzone);

/**
 * @brief Short compass name of a ring position, for LCD text
 * @param[in] led  LED index 0..7 (anything else renders as "-")
 * @return "N", "NE", "E", "SE", "S", "SW", "W", "NW", or "-"
 */
const char *game_direction_name(int led);

/** @brief Reset to IDLE with zeroed scores */
void game_init(game_t *game);

/**
 * @brief Advance the state machine by one poll
 * @param[in,out] game  Game state, updated in place
 * @param[in] input  Joystick direction, button edge, clock, and random candidates
 * @return The transition event, or GAME_EVENT_NONE when nothing changed phase
 *
 * The random candidates are only consumed on the tick a round arms
 * (random_delay_ms, taken as-is — game_task draws it from
 * [GAME_WAIT_MIN_MS, GAME_WAIT_MIN_MS + GAME_WAIT_RANDOM_MS)) and on the
 * tick the wait expires (random_target, normalised into 0..7), which keeps
 * this file free of any RNG so host tests can script both exactly.
 */
game_event_t game_update(game_t *game, const game_input_t *input);

/** @brief Mean reaction time over hits, or 0 when nothing has been hit yet */
uint32_t game_average_ms(const game_t *game);

#endif
