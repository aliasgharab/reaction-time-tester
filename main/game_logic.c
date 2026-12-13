/**
 * @file game_logic.c
 * @author Ali Asghar Bundookwalla (aliasgharab53@gmail.com)
 * @brief Reaction-game rules: direction mapping and state machine (hardware-free)
 * @version 1.0
 * @date 2026-12-13
 *
 * @copyright Copyright (c) 2026
 *
 */

#include "game_logic.h"

int reaction_direction(int x, int y, int center_x, int center_y, int deadzone)
{
    // Diff from centre on each axis (same convention as the original sketch)
    int diff_x = x - center_x;
    int diff_y = y - center_y;

    // Check if joystick is at centre, i.e. joystick is not moving
    if (diff_x > -deadzone && diff_x < deadzone && diff_y > -deadzone && diff_y < deadzone) {
        return -1;
    }

    int dir_x = 0;
    int dir_y = 0;

    // NW--N--NE
    // |-------|
    // W--C--E
    // |-------|
    // SW--S--SE
    if (diff_x > deadzone) {
        dir_x = 1;    // Right
    } else if (diff_x < -deadzone) {
        dir_x = -1;   // Left
    }

    if (diff_y > deadzone) {
        dir_y = 1;    // Down: raw Y rises past centre
    } else if (diff_y < -deadzone) {
        dir_y = -1;   // Up
    }

    if (dir_x == 0 && dir_y == -1) {
        return LED_NORTH;
    }
    if (dir_x == 1 && dir_y == -1) {
        return LED_NORTH_EAST;
    }
    if (dir_x == 1 && dir_y == 0) {
        return LED_EAST;
    }
    if (dir_x == 1 && dir_y == 1) {
        return LED_SOUTH_EAST;
    }
    if (dir_x == 0 && dir_y == 1) {
        return LED_SOUTH;
    }
    if (dir_x == -1 && dir_y == 1) {
        return LED_SOUTH_WEST;
    }
    if (dir_x == -1 && dir_y == 0) {
        return LED_WEST;
    }
    if (dir_x == -1 && dir_y == -1) {
        return LED_NORTH_WEST;
    }

    return -1;
}

const char *game_direction_name(int led)
{
    switch (led) {
    case LED_NORTH:
        return "N";
    case LED_NORTH_EAST:
        return "NE";
    case LED_EAST:
        return "E";
    case LED_SOUTH_EAST:
        return "SE";
    case LED_SOUTH:
        return "S";
    case LED_SOUTH_WEST:
        return "SW";
    case LED_WEST:
        return "W";
    case LED_NORTH_WEST:
        return "NW";
    default:
        return "-";
    }
}

static void to_idle(game_t *game)
{
    game->phase = GAME_IDLE;
    game->outcome = GAME_OUTCOME_NONE;
    game->round = 0;
    game->target_led = -1;
    game->player_led = -1;
    game->reaction_ms = 0;
    game->phase_duration_ms = 0;
}

static void arm_round(game_t *game, const game_input_t *input)
{
    game->phase = GAME_WAITING;
    game->outcome = GAME_OUTCOME_NONE;
    game->target_led = -1;
    game->player_led = -1;
    game->reaction_ms = 0;
    game->phase_started_ms = input->now_ms;
    game->phase_duration_ms = input->random_delay_ms;
}

static void show_result(game_t *game, const game_input_t *input, game_outcome_t outcome)
{
    game->outcome = outcome;
    game->phase = GAME_RESULT;
    game->phase_started_ms = input->now_ms;
    game->phase_duration_ms = GAME_RESULT_HOLD_MS;
}

void game_init(game_t *game)
{
    game->total_rounds = GAME_TOTAL_ROUNDS;
    game->hits = 0;
    game->misses = 0;
    game->total_hit_ms = 0;
    game->best_ms = 0;
    game->phase_started_ms = 0;
    to_idle(game);
}

game_event_t game_update(game_t *game, const game_input_t *input)
{
    // The button wins in every phase: start from idle, abort mid-game,
    // and simply leave game-over back to idle.
    if (input->button_pressed) {
        if (game->phase == GAME_IDLE) {
            game->hits = 0;
            game->misses = 0;
            game->total_hit_ms = 0;
            game->best_ms = 0;
            game->round = 1;
            arm_round(game, input);
            return GAME_EVENT_STARTED;
        }
        bool was_over = game->phase == GAME_OVER;
        to_idle(game);
        return was_over ? GAME_EVENT_NONE : GAME_EVENT_ABORTED;
    }

    switch (game->phase) {
    case GAME_IDLE:
    case GAME_OVER:
        return GAME_EVENT_NONE;

    case GAME_WAITING:
        // Pushing before the light is a false start, even on the expiry tick.
        if (input->direction != -1) {
            game->player_led = input->direction;
            game->misses++;
            show_result(game, input, GAME_OUTCOME_FALSE_START);
            return GAME_EVENT_FALSE_START;
        }
        if (input->now_ms - game->phase_started_ms >= game->phase_duration_ms) {
            // Normalise the candidate into ring range (negative-safe).
            int target = input->random_target % GAME_LED_COUNT;
            if (target < 0) {
                target += GAME_LED_COUNT;
            }
            game->target_led = target;
            game->phase = GAME_STIMULUS;
            game->outcome = GAME_OUTCOME_NONE;
            game->phase_started_ms = input->now_ms;
            return GAME_EVENT_STIMULUS;
        }
        return GAME_EVENT_NONE;

    case GAME_STIMULUS:
        if (input->direction != -1) {
            game->player_led = input->direction;
            game->reaction_ms = input->now_ms - game->phase_started_ms;
            if (input->direction == game->target_led) {
                game->hits++;
                game->total_hit_ms += game->reaction_ms;
                if (game->best_ms == 0 || game->reaction_ms < game->best_ms) {
                    game->best_ms = game->reaction_ms;
                }
                show_result(game, input, GAME_OUTCOME_HIT);
                return GAME_EVENT_HIT;
            }
            game->misses++;
            show_result(game, input, GAME_OUTCOME_WRONG);
            return GAME_EVENT_WRONG;
        }
        if (input->now_ms - game->phase_started_ms >= GAME_RESPONSE_TIMEOUT_MS) {
            game->player_led = -1;
            game->misses++;
            show_result(game, input, GAME_OUTCOME_TIMEOUT);
            return GAME_EVENT_TIMEOUT;
        }
        return GAME_EVENT_NONE;

    case GAME_RESULT:
        if (input->now_ms - game->phase_started_ms >= game->phase_duration_ms) {
            if (game->round >= game->total_rounds) {
                game->phase = GAME_OVER;
                game->outcome = GAME_OUTCOME_NONE;
                return GAME_EVENT_OVER;
            }
            game->round++;
            arm_round(game, input);
            return GAME_EVENT_ROUND_START;
        }
        return GAME_EVENT_NONE;
    }

    return GAME_EVENT_NONE;
}

uint32_t game_average_ms(const game_t *game)
{
    return game->hits > 0 ? game->total_hit_ms / game->hits : 0;
}
