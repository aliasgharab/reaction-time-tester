# Reaction Time Tester (ESP32)

An ESP32 reaction-time game: one LED on an 8-LED WS2812 ring lights up, and
the player pushes a joystick in that LED's direction as fast as possible.
Reaction time is measured over 10 rounds, with average/best on a 16×2 LCD
and sound cues from a buzzer/speaker. This completes the original 2025
Arduino sketch (kept in `legacy/`) as ESP-IDF firmware in the style of the
sibling [flight-controller](https://github.com/aliasgharab/esp32-flight-controller):
one driver per peripheral (`main/*_driver.*`), FreeRTOS tasks with length-1
mailboxes, and all game rules in a hardware-free `game_logic.c`.

Tasks: `game_task` (3), `joystick_task` (3), `button_task` (2),
`led_ring_task` (2), `sound_task` (2), `lcd_task` (1). Game flow per round:
idle chase → press button → waiting (ring dark, random 0.8–2.5 s; pushing
early is a false start) → stimulus (target LED cyan, buzzer beeps) → push
toward it (`0=N, 1=NE, 2=E, 3=SE, 4=S, 5=SW, 6=W, 7=NW`, 100-count deadzone
around the boot-captured centre). Correct direction records the reaction
time; wrong direction or nothing within 2 s ends the round. After 10 rounds
the LCD shows average/best times and hit count; the button returns to idle
and aborts mid-game.

Status: firmware complete, host-tested (`tests/run.sh`), and verified live
in the Wokwi simulator (13 Dec 2026: idle/waiting/stimulus/hit/timeout
paths, hit logged at 390 ms in scripted play — see
[`docs/TEST-REPORT.md`](docs/TEST-REPORT.md)); not yet re-verified on real
hardware since the ESP-IDF port. Open: flash the bench prototype and check
LCD timing, joystick centre/deadzone on the Freenove module, and
buzzer+speaker levels; eventual KiCAD PCB (from the original sketch's
task list).

## Wiring

Prototype runs on an ESP32-WROVER (Freenove kit, as in the original
sketch); firmware targets plain `esp32`.

| Signal | GPIO | Notes |
|---|---|---|
| WS2812 ring DIN | 2 | 8 LEDs, GRB, driven via RMT (`espressif/led_strip`) |
| Joystick VRX / VRY | 39 / 36 | ADC1 input-only pins (VN/VP); stick centred at boot, centre captured |
| LCD SDA / SCL | 21 / 22 | PCF8574 backpack at 0x27, shared-bus mutex |
| Start button | 5 | Active-low, internal pull-up; start/abort/dismiss |
| Buzzer / Speaker | 4 / 15 | One LEDC timer drives both with the same tones |

## Build and flash

```bash
source ~/.espressif/v6.0.1/esp-idf/export.sh
idf.py set-target esp32 build
idf.py -p /dev/ttyUSB0 flash monitor
```

Host tests (gcc only, no hardware): `tests/run.sh` — direction mapping and
deadzone, false starts, aborts, wrong-way/timeout rounds, and a full
scripted 10-round game.

## Wokwi simulation

A pin-for-pin replica lives in
[`sim/wokwi-reaction/`](sim/wokwi-reaction/). Quickest run: open
[wokwi.com/projects/new/esp32](https://wokwi.com/projects/new/esp32),
replace `diagram.json` with that folder's, F1 → "Upload Firmware and Start
Simulation…", pick `reaction-tester-wokwi.uf2` from the
[v1.0.0 release](https://github.com/aliasgharab/reaction-time-tester/releases/tag/v1.0.0).
Simulator builds invert both joystick axes (Wokwi's module is mirrored vs
the Freenove) behind `CONFIG_REACTION_WOKWI_JOYSTICK_INVERT`. Details and
headless-run commands:
[`sim/wokwi-reaction/README.md`](sim/wokwi-reaction/README.md).
