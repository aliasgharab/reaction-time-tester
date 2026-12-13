# Reaction Time Tester (ESP32)

An ESP32 reaction-time game: a random LED on an 8-LED WS2812 ring lights up,
and the player has to push a joystick in that LED's direction as fast as
possible. Reaction time is measured in milliseconds over 10 rounds, with
average/best scores on a 16×2 LCD and sound cues from a buzzer/speaker.

This repo completes the original 2025 Arduino sketch (preserved verbatim in
[`legacy/`](legacy/)) in the ESP-IDF driver/task style of the sibling
[`flight-controller`](../esp32/flight-controller) project: one hand-written driver
per peripheral, FreeRTOS tasks communicating through length-1 mailboxes, a
hardware-free `game_logic.c` for every rule of the game, and host tests for
that logic.

![In Wokwi: idle LCD readout with the ring chase](sim/wokwi-reaction/simulation-idle-lcd.png)

## How it works

### Playing the game

1. **Idle** — the ring shows a rotating chase and the LCD shows live raw
   joystick counts (`X2048 Y2048` in sim). Press the button to start.
2. **Waiting** — ring dark, LCD prompts "WAIT FOR LIGHT..". After a random
   0.8–2.5 s wait one LED lights. Pushing the stick early is a **false start**.
3. **Stimulus** — the target LED lights cyan and the reaction clock starts
   (the buzzer beeps 880 Hz). Push the joystick toward that LED:
   - correct direction → **hit**, reaction time recorded (green flash, two-tone beep);
   - any other direction → **wrong way** (magenta flash, low buzz);
   - nothing within 2 s → **too slow** (whole ring magenta).
4. After 10 rounds the LCD shows your **average** and **best** reaction
   times and hit count. The button dismisses back to idle (and aborts
   mid-game at any point).

Direction mapping (same numbering as the original sketch's `getLED()`):
`0=N, 1=NE, 2=E, 3=SE, 4=S, 5=SW, 6=W, 7=NW`, with a 100-count raw deadzone
around the boot-captured stick centre.

### Firmware architecture

```
joystick_task ──(mailbox)──► game_task ──(snapshot mailbox)──► led_ring_task
button_taskcharacter ──┘          │   └────────────────────► lcd_task
sound_task  ◄──(tone queue)───────┘
```

| Module | Role |
|---|---|
| `main/joystick_driver.*` | ADC1 oneshot on GPIO36/39, 10-sample averaging, boot centre capture, 10 ms sampling task |
| `main/gpio_driver.*` | Start button (GPIO5, active-low) ISR → debounce task → press counter |
| `main/game_logic.*` | **All game rules**, hardware-free (host-tested): direction mapping, state machine, scoring |
| `main/game_task.*` | ESP glue: polls inputs every 10 ms, inverts axes in Wokwi builds, draws random wait/target, cues sounds |
| `main/led_ring_driver.*` | WS2812 ring via `espressif/led_strip` (RMT), renders the game snapshot at 50 Hz |
| `main/lcd_driver.*` | Hand-written PCF8574 driver for the 16×2 LCD, renders snapshot at 10 Hz (rewrites only changed lines) |
| `main/i2c_driver.*` | Shared I2C bus + mutex (same pattern as the flight controller) |
| `main/sound_driver.*` | LEDC tones on buzzer GPIO4 and speaker GPIO15 from one timer, queued via `sound_task` |

## Hardware wiring (real prototype)

| Part | ESP32 pin | Notes |
|---|---|---|
| WS2812 ring DIN | GPIO2 | 8 LEDs, GRB (original `LED_PIN`/`LED_COUNT`) |
| Joystick VRX / VRY | GPIO39 / GPIO36 | Input-only ADC1 pins (VN/VP); stick must be centred at boot |
| LCD SDA / SCL | GPIO21 / GPIO22 | I2C backpack at 0x27, 5 V power |
| Start button | GPIO5 | Active-low, internal pull-up (original `INTERRUPT_PIN`) |
| Buzzer / Speaker | GPIO4 / GPIO15 | Both driven with the same LEDC tones |

## Simulation in Wokwi

Two ready-made circuits live in [`sim/`](sim/), matching the real wiring
pin-for-pin as far as Wokwi parts allow:

- [`sim/wokwi-reaction/`](sim/wokwi-reaction/) — this game (ESP32 devkit,
  8-LED ring, joystick, LCD1602-I2C, buzzer, button).
- [`sim/wokwi-flight-controller/`](sim/wokwi-flight-controller/) — the
  sibling flight controller on the same simulator (MPU-6050 + SSD1306 on a
  shared I2C bus, joystick, arm/mode buttons, LEDs, buzzer; L293D+motor
  shown as PWM/FWD/REV indicator LEDs because Wokwi has no L293D/DC-motor
  part — see its README).

**Quickest way to run the reaction game online:** open
[wokwi.com/projects/new/esp32](https://wokwi.com/projects/new/esp32),
replace `diagram.json` with [`sim/wokwi-reaction/diagram.json`](sim/wokwi-reaction/diagram.json),
press F1 → *"Upload Firmware and Start Simulation…"* and pick
`reaction-tester-wokwi.uf2` from the
[v1.0.0 release](../../releases) (or build it yourself, below). Then click
the red button, wait for a ring LED, and push the joystick toward it.
Sound comes from Wokwi's simulated buzzer through your browser audio —
in a headless/automated browser there is no audible output, so beeps are
verified there by their serial/LCD events instead (see
[`docs/TEST-REPORT.md`](docs/TEST-REPORT.md)).

For VS Code / `wokwi-cli`, each sim folder has a `wokwi.toml` pointing at
the ESP-IDF build output. Note the reaction firmware needs the
simulator-specific build (Wokwi's joystick module is mirrored relative to
the Freenove module, so both axes are inverted behind
`CONFIG_REACTION_WOKWI_JOYSTICK_INVERT`):

```bash
source ~/.espressif/v6.0.1/esp-idf/export.sh
idf.py -B build-wokwi -DSDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.wokwi" set-target esp32 build
idf.py -B build-wokwi uf2   # build-wokwi/uf2.bin for the online simulator
/tmp/opencode/wokwi/wokwi-cli lint sim/wokwi-reaction/diagram.json   # or your wokwi-cli
WOKWI_CLI_TOKEN=... wokwi-cli sim/wokwi-reaction --expect-text "Round 1 target"  # headless run needs a free token from wokwi.com/dashboard/ci
```

## Build & flash (real hardware)

```bash
source ~/.espressif/v6.0.1/esp-idf/export.sh
idf.py set-target esp32 build
idf.py -p /dev/ttyUSB0 flash monitor
```

## Tests

```bash
tests/run.sh   # host tests for game_logic.c (gcc only, no hardware)
```

Covers the direction mapping (all 8 directions, deadzone boundaries),
false starts, aborts, wrong-way and timeout rounds, a full scripted
10-round game with known reaction times (average/best arithmetic), and
random-target normalisation. ESP-IDF builds (real + Wokwi variants),
`wokwi-cli lint`, and live Wokwi runs of both this firmware and the flight
controller are recorded in [`docs/TEST-REPORT.md`](docs/TEST-REPORT.md).

## Repository layout

```
main/                  ESP-IDF firmware (drivers + game_logic + game_task)
tests/                 Host tests for game_logic.c
legacy/                Original 2025 Arduino sketch, preserved as found
sim/wokwi-reaction/        Wokwi circuit + wokwi.toml + run screenshots
sim/wokwi-flight-controller/  Flight-controller Wokwi circuit + screenshots
docs/TEST-REPORT.md    Build/lint/simulation evidence and how to reproduce
```

## Licence

BSD 2-Clause — see [`LICENSE`](LICENSE). The `legacy/` Arduino sketch and
`LiquidCrystal_I2C` files are the author's own earlier work, kept under the
same licence.
