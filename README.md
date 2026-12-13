# Reaction Time Tester (ESP32)

An ESP32 reaction-time game: one LED on an 8-LED WS2812 ring lights up, and
the player pushes a joystick in that LED's direction as fast as possible.
Reaction time is measured over 10 rounds, with average/best on a 16×2 LCD
and sound cues from a buzzer/speaker.

This completes the original 2025 Arduino sketch (kept in `legacy/`) as
ESP-IDF firmware in the style of the sibling
[flight-controller](https://github.com/aliasgharab/esp32-flight-controller):
one driver per peripheral (`main/*_driver.*`), FreeRTOS tasks with length-1
mailboxes, and all game rules in a hardware-free `game_logic.c` with host
tests.

![In Wokwi: idle LCD readout with the ring chase](sim/wokwi-reaction/simulation-idle-lcd.png)

## How to play

1. **Idle** — rotating ring chase, LCD shows live joystick counts. Press the
   button to start.
2. **Waiting** — ring dark, "WAIT FOR LIGHT..". After a random 0.8–2.5 s one
   LED lights (cyan, buzzer beeps 880 Hz). Pushing early is a false start.
3. **Stimulus** — push toward the lit LED: correct direction records the
   reaction time; wrong direction or nothing within 2 s ends the round.
4. After 10 rounds the LCD shows average/best times and hit count. The
   button returns to idle and aborts mid-game.

Directions: `0=N, 1=NE, 2=E, 3=SE, 4=S, 5=SW, 6=W, 7=NW`, with a 100-count
deadzone around the boot-captured stick centre.

## Wiring (real prototype)

| Part | ESP32 pin | Notes |
|---|---|---|
| WS2812 ring DIN | GPIO2 | 8 LEDs |
| Joystick VRX / VRY | GPIO39 / GPIO36 | Input-only ADC1 pins; stick centred at boot |
| LCD SDA / SCL | GPIO21 / GPIO22 | PCF8574 backpack at 0x27 |
| Start button | GPIO5 | Active-low, internal pull-up |
| Buzzer / Speaker | GPIO4 / GPIO15 | Same LEDC tones |

## Build and flash

```bash
source ~/.espressif/v6.0.1/esp-idf/export.sh
idf.py set-target esp32 build
idf.py -p /dev/ttyUSB0 flash monitor
tests/run.sh   # host tests for game_logic.c (gcc only, no hardware)
```

Tests cover direction mapping/deadzone, false starts, aborts, wrong-way and
timeout rounds, and a full scripted 10-round game. Build/lint/simulation
evidence: [`docs/TEST-REPORT.md`](docs/TEST-REPORT.md).

## Wokwi simulation

Circuit in [`sim/wokwi-reaction/`](sim/wokwi-reaction/), same wiring
pin-for-pin. Quickest run: open
[wokwi.com/projects/new/esp32](https://wokwi.com/projects/new/esp32),
paste that folder's `diagram.json`, F1 → "Upload Firmware and Start
Simulation…", pick `reaction-tester-wokwi.uf2` from the
[v1.0.0 release](https://github.com/aliasgharab/reaction-time-tester/releases/tag/v1.0.0).

Simulator builds invert both joystick axes (Wokwi's module is mirrored)
behind `CONFIG_REACTION_WOKWI_JOYSTICK_INVERT`; build that variant with:

```bash
source ~/.espressif/v6.0.1/esp-idf/export.sh
idf.py -B build-wokwi -DSDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.wokwi" set-target esp32 build
idf.py -B build-wokwi uf2
```

Details and headless-run commands: [`sim/wokwi-reaction/README.md`](sim/wokwi-reaction/README.md).

## Licence

BSD 2-Clause — see [`LICENSE`](LICENSE) (applies to `legacy/` too).
