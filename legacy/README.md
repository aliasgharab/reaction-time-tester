# Legacy Arduino sketch (2025)

`sketch_nov15a.ino` is the original Reaction Time Tester as found on the
external drive (`PC BACKUP 19-04-26/Other Files/Projects/1 - make name/`),
preserved byte-for-byte, with its vendored `LiquidCrystal_I2C` copy.

State of the original work, per its own header (modification 11/20/25,
file saved 21 Dec 2025):

- Phase: *"Getting functionalities of all components working"* — joystick
  direction → LED mapping with deadzone, LCD x/y readout, FreeRTOS tasks
  (joystick/LED/LCD) sharing state through one mutex, button interrupt
  toggling cyan/magenta.
- Not yet done at that point: the reaction-testing sequence itself, the
  sound task (buzzer vs speaker vs SD-card sound undecided), the planned
  migration to a multi-file structure, and eventually a KiCAD PCB.

Known defect: `currentLED` is used in `TaskJoystick`/`TaskLED` but never
declared, so the sketch as saved does not compile.

The completed ESP-IDF firmware in `../main/` keeps the same wiring,
component behaviours, colours and direction mapping, fixes that defect,
and finishes the items above. Arduino dependencies of the legacy sketch
(not vendored here): `Freenove_WS2812_Lib_for_ESP32`, `Arduino_FreeRTOS`,
and the Freenove Ultimate Starter Kit for ESP32 libraries copy.
