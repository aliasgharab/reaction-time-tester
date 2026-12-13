// Host tests for main/game_logic.c. Run: tests/run.sh
#include "game_logic.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

// Original sketch's measured stick centre.
#define CX 1802
#define CY 1890

static game_event_t step(game_t *g, uint32_t now, int dir, bool btn, uint32_t delay, int target)
{
    game_input_t in = {
        .now_ms = now,
        .direction = dir,
        .button_pressed = btn,
        .random_delay_ms = delay,
        .random_target = target,
    };
    return game_update(g, &in);
}

static void test_direction(void)
{
    // Centred and just inside the deadzone: no direction.
    assert(reaction_direction(CX, CY, CX, CY, 100) == -1);
    assert(reaction_direction(CX + 99, CY - 99, CX, CY, 100) == -1);
    // Exactly on the deadzone boundary counts as neutral on that axis
    // (verbatim getLED() semantics: abs(diff) < DEADZONE check, diff > DEADZONE push).
    assert(reaction_direction(CX + 100, CY, CX, CY, 100) == -1);
    assert(reaction_direction(CX + 100, CY + 500, CX, CY, 100) == LED_SOUTH);

    // The eight pushes, using the sketch's numbering.
    assert(reaction_direction(CX, CY - 500, CX, CY, 100) == LED_NORTH);
    assert(reaction_direction(CX + 500, CY - 500, CX, CY, 100) == LED_NORTH_EAST);
    assert(reaction_direction(CX + 500, CY, CX, CY, 100) == LED_EAST);
    assert(reaction_direction(CX + 500, CY + 500, CX, CY, 100) == LED_SOUTH_EAST);
    assert(reaction_direction(CX, CY + 500, CX, CY, 100) == LED_SOUTH);
    assert(reaction_direction(CX - 500, CY + 500, CX, CY, 100) == LED_SOUTH_WEST);
    assert(reaction_direction(CX - 500, CY, CX, CY, 100) == LED_WEST);
    assert(reaction_direction(CX - 500, CY - 500, CX, CY, 100) == LED_NORTH_WEST);

    const char *names[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
    for (int i = 0; i < 8; i++) {
        assert(strcmp(game_direction_name(i), names[i]) == 0);
    }
    assert(strcmp(game_direction_name(-1), "-") == 0);
    assert(strcmp(game_direction_name(8), "-") == 0);
}

static void test_false_start(void)
{
    game_t g;
    game_init(&g);
    assert(g.phase == GAME_IDLE && game_average_ms(&g) == 0);

    assert(step(&g, 1000, -1, true, 1500, LED_EAST) == GAME_EVENT_STARTED);
    assert(g.phase == GAME_WAITING && g.round == 1);

    // Push 500 ms before the light: false start, round scored as a miss.
    assert(step(&g, 2000, LED_SOUTH, false, 0, 0) == GAME_EVENT_FALSE_START);
    assert(g.phase == GAME_RESULT && g.outcome == GAME_OUTCOME_FALSE_START);
    assert(g.misses == 1 && g.hits == 0 && g.player_led == LED_SOUTH);

    // Result hold expires: round 2 arms with the new random delay.
    assert(step(&g, 2000 + GAME_RESULT_HOLD_MS, -1, false, 900, 0) == GAME_EVENT_ROUND_START);
    assert(g.phase == GAME_WAITING && g.round == 2);
    assert(g.phase_duration_ms == 900);
}

static void test_abort(void)
{
    game_t g;
    game_init(&g);
    assert(step(&g, 0, -1, true, 1000, 0) == GAME_EVENT_STARTED);
    assert(step(&g, 500, -1, true, 0, 0) == GAME_EVENT_ABORTED);
    assert(g.phase == GAME_IDLE && g.round == 0);
}

static void test_full_game(void)
{
    game_t g;
    game_init(&g);

    // Round 1: clean hit at 232 ms on East.
    assert(step(&g, 1000, -1, true, 800, 0) == GAME_EVENT_STARTED);
    assert(step(&g, 1799, -1, false, 0, LED_EAST) == GAME_EVENT_NONE);
    assert(step(&g, 1800, -1, false, 0, LED_EAST) == GAME_EVENT_STIMULUS);
    assert(g.phase == GAME_STIMULUS && g.target_led == LED_EAST);
    assert(step(&g, 2032, LED_EAST, false, 0, 0) == GAME_EVENT_HIT);
    assert(g.reaction_ms == 232 && g.hits == 1 && g.best_ms == 232);
    assert(g.total_hit_ms == 232 && game_average_ms(&g) == 232);

    // Round 2: wrong way (pushed North, target was South-West).
    uint32_t now = 2032 + GAME_RESULT_HOLD_MS;  // 3832
    assert(step(&g, now, -1, false, 1000, 0) == GAME_EVENT_ROUND_START);
    now += 1000;                                // 4832: stimulus
    assert(step(&g, now, -1, false, 0, LED_SOUTH_WEST) == GAME_EVENT_STIMULUS);
    now += 68;                                  // 4900: wrong push
    assert(step(&g, now, LED_NORTH, false, 0, 0) == GAME_EVENT_WRONG);
    assert(g.outcome == GAME_OUTCOME_WRONG && g.misses == 1 && g.player_led == LED_NORTH);

    // Round 3: timeout, no push inside the 2000 ms window.
    now += GAME_RESULT_HOLD_MS;                 // 6700: round 3 arms
    assert(step(&g, now, -1, false, 500, 0) == GAME_EVENT_ROUND_START);
    now += 500;                                 // 7200: stimulus
    assert(step(&g, now, -1, false, 0, LED_NORTH_WEST) == GAME_EVENT_STIMULUS);
    now += GAME_RESPONSE_TIMEOUT_MS;            // 9200: window expired
    assert(step(&g, now, -1, false, 0, 0) == GAME_EVENT_TIMEOUT);
    assert(g.outcome == GAME_OUTCOME_TIMEOUT && g.misses == 2 && g.player_led == -1);

    // Rounds 4..10: scripted hits with known reaction times.
    static const uint32_t reactions[] = {300, 250, 400, 200, 350, 280, 310};
    for (int r = 0; r < 7; r++) {
        int target = r % 8;
        now += GAME_RESULT_HOLD_MS;
        assert(step(&g, now, -1, false, 600, 0) == GAME_EVENT_ROUND_START);
        assert(g.round == (uint8_t)(r + 4));
        now += 600;
        assert(step(&g, now, -1, false, 0, target) == GAME_EVENT_STIMULUS);
        now += reactions[r];
        assert(step(&g, now, target, false, 0, 0) == GAME_EVENT_HIT);
    }

    // Last result hold expires into game over.
    now += GAME_RESULT_HOLD_MS;
    assert(step(&g, now, -1, false, 0, 0) == GAME_EVENT_OVER);
    assert(g.phase == GAME_OVER);
    assert(g.hits == 8 && g.misses == 2);
    assert(g.total_hit_ms == 232 + 300 + 250 + 400 + 200 + 350 + 280 + 310);
    assert(game_average_ms(&g) == 290);  // 2322 / 8, integer division
    assert(g.best_ms == 200);

    // Button dismisses game over back to idle (quietly), scores kept for the LCD until next start.
    assert(step(&g, now + 100, -1, true, 0, 0) == GAME_EVENT_NONE);
    assert(g.phase == GAME_IDLE && g.hits == 8);
}

static void test_target_normalisation(void)
{
    game_t g;
    game_init(&g);
    assert(step(&g, 0, -1, true, 100, -3) == GAME_EVENT_STARTED);
    assert(step(&g, 100, -1, false, 0, -3) == GAME_EVENT_STIMULUS);
    assert(g.target_led == LED_SOUTH_WEST);  // -3 normalised into 0..7 = 5

    assert(step(&g, 200, -1, true, 0, 0) == GAME_EVENT_ABORTED);
    assert(step(&g, 300, -1, true, 100, 11) == GAME_EVENT_STARTED);
    assert(step(&g, 400, -1, false, 0, 11) == GAME_EVENT_STIMULUS);
    assert(g.target_led == LED_SOUTH_EAST);  // 11 % 8 = 3
}

int main(void)
{
    test_direction();
    test_false_start();
    test_abort();
    test_full_game();
    test_target_normalisation();
    printf("test_game_logic: all tests passed\n");
    return 0;
}
