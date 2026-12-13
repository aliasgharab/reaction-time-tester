# Wokwi simulation — ESP32 Flight Controller

The sibling flight-controller prototype
([`~/projects/esp32/flight-controller`](../../../esp32/flight-controller) locally,
github.com/aliasgharab/esp32-flight-controller)
rebuilt in Wokwi, to test its real ESP-IDF firmware
(`flight_controller.bin` / UF2) in simulation. Diagram validated with
`wokwi-cli lint` (v0.29.1) and run live — boot detections, arming, and PID
response are recorded in [`docs/TEST-REPORT.md`](../../docs/TEST-REPORT.md).

![Boot in Wokwi: OLED shows attitude, MANUAL DISARMED](simulation-boot-oled.png)
![Armed, full stick: PID responds, motor −100](simulation-armed-pid.png)

## Wiring vs the real prototype

| Signal | Real ESP32-WROVER pin | Wokwi wiring | Notes |
|---|---|---|---|
| IMU SDA / SCL | GPIO23 / GPIO22 | `esp:D23` / `esp:D22` | `wokwi-mpu6050`, AD0 → GND (0x68, matching firmware) |
| OLED SDA / SCL | GPIO23 / GPIO22 | same pins | `board-ssd1306` at 0x3C on the shared bus |
| Joystick VRX / VRY | GPIO32 / GPIO33 | `esp:D32` / `esp:D33` | `wokwi-analog-joystick` |
| Joystick SW (mode) | GPIO25 | `esp:D25` | Click the joystick centre; toggles MANUAL/STABILIZE |
| ARM button | GPIO21 | pushbutton to `esp:D21` | Active-low |
| ARM LED / MODE LED | GPIO14 / GPIO12 | red / green LED via 220 Ω | As wired on the bench |
| Buzzer | GPIO15 | `buzzer1:2 → esp:D15` | Active buzzer, beeps on arm/mode edges |
| Motor PWM (EN1) | GPIO26 | yellow LED via 220 Ω | **Substitute:** see below |
| Motor IN1 / IN2 | GPIO27 / GPIO13 | green (FWD) / blue (REV) LEDs via 220 Ω | **Substitute:** see below |

### Substitutions (Wokwi part gaps)

- **ESP32-WROVER module → `wokwi-esp32-devkit-v1`.** Wokwi has no WROVER
  board; same ESP32 chip target, and the firmware's `sdkconfig` has PSRAM
  disabled, so no board-attribute mismatch.
- **L293D + DC motor → three indicator LEDs.** Wokwi's official part
  library has no L293D and no plain DC motor (`wokwi-cli lint` rejects
  community `wokwi-l298n`/`wokwi-dc-motor` types), so the driver's three
  outputs are shown directly: yellow LED brightness = PWM duty on EN1,
  green = IN1 (forward), blue = IN2 (reverse). Observable behaviour is the
  same signal the L293D would receive on the bench.

### Known simulation quirk

Wokwi's joystick HORZ falls to 0 V when pushed right, opposite to the
bench module, so in sim a right push reads as −100% X: in MANUAL the motor
indicator goes full reverse (−100) instead of forward. The flight
firmware has no axis-invert option (unlike the reaction tester build);
either accept the mirror in sim or push left for "forward". PID setpoint
signs follow the stick reading either way (full deflection → ∓30° roll
setpoint), which is what the live test recorded.

## Run it

1. Build the flight controller firmware and its UF2:
   `idf.py build && idf.py uf2` in the flight-controller project
   (or take `flight-controller-wokwi.uf2` from this repo's v1.0.0 release).
2. At [wokwi.com/projects/new/esp32](https://wokwi.com/projects/new/esp32),
   replace `diagram.json` with this folder's, then
   F1 → **Upload Firmware and Start Simulation…** → pick the UF2.
3. Expect serial `IMU: Detected MPU-6050 (WHO_AM_I 0x68)` and
   `DISPLAY: SSD1306 detected at I2C address 0x3C`.
4. Click the red ARM button (red LED + beep), then hold the joystick in a
   direction: OLED leaves DISARMED, PID logs setpoints, and the
   PWM/FWD/REV LEDs show the motor command. Click the joystick centre to
   toggle MANUAL/STABILIZE (green MODE LED).

`wokwi.toml` here points at `../../../esp32/flight-controller/build/…`, i.e.
it assumes this repo (`~/projects/reaction-time-tester`) sits next to the
flight-controller checkout (`~/projects/esp32/flight-controller`); adjust
the two paths if you clone it elsewhere. The same circuit also lives in
the flight-controller repo itself (`sim/wokwi-flight-controller/`), where
its `wokwi.toml` points at that repo's own `build/`.
