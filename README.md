# Emosync

A pair of small ESP32 robots that show animated emotions on an OLED face and are planned to sync them with each other over the internet.

## Status

| Stage | What it adds | State |
| --- | --- | --- |
| 1 | ESP32, OLED, touch sensor and LED on a breadboard | Code written, not yet tested on hardware |
| 2 | Animated face with ten expressions and touch reactions | Code written, not yet tested on hardware |
| 3 | MQTT messages between the robots | Not started |
| 4 | Drawing web page, with drawings shown on the robots | Not started |
| 5 | Emotional sync, rechargeable power, both robots together | Power system designed, not built |

![The ten expressions](firmware/stage2/expressions.png)

## Folders

- `firmware/stage1/EmotionSync`: hardware test sketch
- `firmware/stage2/EmotionSync`: animated face sketch
- `firmware/tests`: tests for the touch, LED, display and face code that run on a PC (they also need the Adafruit GFX Library source)
- `docs`: guides and the power design

## Getting started

1. Follow the [stage 1 guide](docs/stage1-wiring-upload-test.md) for wiring, Arduino IDE setup and upload.
2. Continue with the [stage 2 guide](docs/stage2-animated-face.md).

Where a guide says to unzip a file, open the matching `EmotionSync.ino` from the folders above instead. Keep the sketch folder name `EmotionSync`, because the Arduino IDE requires it to match the `.ino` file.

The planned battery and charging circuit is in the [power system design](docs/power-system-design.md).
