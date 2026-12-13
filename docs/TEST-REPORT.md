# Test report — Reaction Time Tester completion (13 Dec 2026)

Everything below was run on this machine (Fedora, ESP-IDF v6.0.1) and in the
online Wokwi simulator against the circuits in [`sim/`](../sim/). Reproduce
commands are included so each line can be re-checked.

## 1. Host tests — game logic

```bash
tests/run.sh
# test_game_logic: all tests passed
```

Asserts: all 8 direction mappings + deadzone boundary semantics;
false start; button abort; wrong-way and timeout rounds; a full scripted
10-round game (8 hits, 2 misses, total 2322 ms, average 290 ms, best
200 ms); game-over dismissal; random-target normalisation (−3 → SW, 11 → SE).

## 2. ESP-IDF builds

```bash
idf.py set-target esp32 build                                    # real hardware
idf.py -B build-wokwi -DSDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.wokwi" set-target esp32 build
idf.py uf2  /  idf.py -B build-wokwi uf2                          # online-simulator images
```

| Build | App binary | UF2 |
|---|---|---|
| Reaction tester (real) | `reaction_tester.bin`, 201,536 B, 81% of the 1 MB app partition free | 261,632 B |
| Reaction tester (Wokwi axes inverted) | — | 261,632 B |

Verified scoping: `CONFIG_REACTION_WOKWI_JOYSTICK_INVERT=1` is present in
`build-wokwi/config/sdkconfig.h` and absent from the real build's — the
inversion cannot leak into hardware firmware.

## 3. Wokwi diagram lint (wokwi-cli v0.29.1)

```
wokwi-cli lint sim/wokwi-reaction/diagram.json -> Found 1 info, exit 0
```

The single info is `wokwi-esp32-devkit-v1` being an undocumented (but
standard template) board type.

## 4. Live Wokwi run — Reaction Time Tester

Run in the browser simulator (custom-firmware upload of the Wokwi UF2
against `sim/wokwi-reaction/diagram.json`), driven by scripted mouse input
on the button/joystick parts. Serial evidence:

```
I JOYSTICK: Center captured: X 2048 raw, Y 2048 raw
I LCD: LCD ready at 0x27
I GPIO: Button press #1
I GAME: Round 1 target SW
I GAME: Round 1 hit S in 390 ms        <- scripted correct push (later round)
```

Observed behaviour, in order:

- **Idle:** LCD `REACTION TESTER` / `X2048 Y2048`; ring chase animation.
- **Button:** press debounced and counted; game arms, LCD `ROUND 1/10 / WAIT FOR LIGHT..`.
- **Stimulus → hit:** scripted joystick push to the lit direction logged
  `Round 1 hit S in 390 ms` on a fresh game (scripted-input latency
  included), green result flash.
- **Wrong way:** pushing South against a South-West target ended the round
  as a miss and advanced the game (observed in serial round progression).
- **Timeout:** LCD `TOO SLOW! / TARGET: S` with the whole ring magenta
  ([screenshot](../sim/wokwi-reaction/simulation-timeout.png)).
- **Sound:** stimulus/hit/miss tones are queued on every transition
  (`sound_driver` → LEDC on GPIO4). The automated browser is headless and
  produces no audible output, so beeps could not be heard or recorded
  here; they are part of the same event path as the logged transitions
  above. On a desktop browser the Wokwi buzzer part plays them audibly.

## 5. Not covered / limits

- **Headless Wokwi CI runs** (`wokwi-cli` simulation) require a free
  `WOKWI_CLI_TOKEN` from wokwi.com/dashboard/ci; none was available in this
  environment, so live runs were done in the browser simulator instead.
  The ready-made command is in the README.
- **Audible buzzer verification** needs a desktop browser (see §4).
- **Real-hardware behaviour** (LCD timing on the actual backpack, joystick
  centre values on the Freenove module, LEDC tone quality on the active
  buzzer + speaker) still needs the bench prototype; the firmware keeps
  the original sketch's pins and conventions so no rewiring is required.
- The flight controller's Wokwi circuit and tests live in its own repo
  (github.com/aliasgharab/esp32-flight-controller), not here.
