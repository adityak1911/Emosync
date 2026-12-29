# EmotionSync: handoff for Claude Code

A pair of cute, rechargeable ESP32 robots that show animated emotions, react to touch and sync over the internet. Read `PROJECT_HANDOFF.md` first for everything done so far. The full plan is in `docs/master-plan.md`. Message formats for stage 3 onwards are in `docs/feature-plan-and-message-protocol.md`.

## State on 2026-12-29

- Stage 1 (hardware test) and stage 2 (animated face) are written and compile. Neither has run on a real ESP32 yet.
- The first upload stopped because COM3 was not there. The updated script found the ESP32 on COM4 (CH9102 USB chip) and started compiling at 18:22 India time. No upload result was in the log when this was written, so read `logs\stage1-log.txt` first.
- Stages 3 to 6 (internet link, webpage, sync and power, shared pet) are designed but not coded.
- The 3D-printed body in `enclosure` is designed but not printed. It comes last.

## Next step

1. If `logs\stage1-log.txt` has no `[RESULT] FINISHED` line, run `flash-robot.cmd` for stage 1. It uploads, reads the serial output for 60 seconds and writes `logs\stage1-log.txt`. It ends with a pause that needs a key press.
2. While it reads, ask the user to tap the touch sensor 5 times and hold it for 2 seconds. Ask what the OLED and LED show, because the log cannot tell.
3. Fix any failure, then run `flash-robot.cmd 2` for the animated face.
4. Start stage 3 only after both stages pass on the real robot.

This folder is already a Git repository, and its first commit is pushed to https://github.com/adityak1911/Emosync. `create-github-repo.cmd` did that and does not need to run again. Not checked yet: whether its last step, inviting jenybhatt as a collaborator, worked. The master plan still lists the repo as not created, which is out of date.

## What the user decided

- They have parts for one robot only: ESP32 DevKit, a 0.96 inch OLED (128 x 64, sold as SSD1306 but actually an SH1106 clone) and TTP223B touch sensor. One robot must work fully alone, and sync by itself when a second one is connected.
- Hardware first, then software, then the outer cover.
- Only people with the pairing link can send to the robots, and messages are encrypted.
- Use economical parts and no paid services. Keep replies short.

## Hardware

| Part | ESP32 pin |
| --- | --- |
| OLED SDA, SCL | D21, D22 |
| TTP223B output | D27 |
| LED, long leg through 220 ohm | D26 |
| OLED and touch VCC, GND | 3V3, GND |

Follow the labels printed on the OLED, because some boards swap VCC and GND. Leave VIN empty until the power stage.

## Rules for the code

- Board: `esp32:esp32:esp32doit-devkit-v1`, ESP32 core 3.x or newer. Libraries: Adafruit SH110X, GFX and BusIO (the OLED is an SH1106, not SSD1306).
- The sketch folder must be named `EmotionSync`.
- Nothing in `loop()` may block. Run network work in its own task.
- Never wait for the other robot, and never send on a reaction as a new emotion.
- Keep TLS certificate checks on. Keep Wi-Fi passwords and the pairing key out of Git.
