#!/bin/sh
# Host tests for the hardware-free code in main/game_logic.c (needs only gcc).
set -e
cd "$(dirname "$0")"
gcc -std=c11 -Wall -Wextra -Werror -I../main -o /tmp/test_game_logic.$$ \
    test_game_logic.c ../main/game_logic.c
/tmp/test_game_logic.$$
rm -f /tmp/test_game_logic.$$
