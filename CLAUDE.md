# EmotionSync: handoff for Claude Code

A pair of cute, rechargeable ESP32 robots that show animated emotions, react to touch and sync over the internet. Read `PROJECT_HANDOFF.md` first for everything done so far. The full plan is in `docs/master-plan.md`. Message formats for stage 3 onwards are in `docs/feature-plan-and-message-protocol.md`.

## State on 2026-12-29

- Stage 1 (hardware test) and stage 2 (animated face) **both passed on the real ESP32** (COM4, CH9102 USB chip). The OLED turned out to be an SH1106 clone sold as "SSD1306"; both stages were switched to the Adafruit SH110X driver, which fixed an unclear picture.
- Stage 2's full interactive test list (typing `0`-`9`, `t`, `b` in the Serial Monitor) has not been run yet; only the idle face, blinking and touch reactions were confirmed during the 60-second automated listen.
- Now adding to stage 3: BLE Wi-Fi provisioning from an Android phone (Web Bluetooth, no app store) and over-the-air firmware updates. Designed in the docs, not coded yet.
- Stages 4 to 6 (webpage for drawings/messages, sync and power, shared pet) are designed but not coded.
- The 3D-printed body in `enclosure` is designed but not printed. It comes last.

## Next step

1. Check flash size headroom (BLE + Wi-Fi + TLS can overflow the default partition scheme) before building stage 3.
2. Build stage 3: NVS-stored Wi-Fi credentials and robot ID (never compiled into the `.bin`, since OTA makes it public), BLE setup mode with an encrypted pairing passkey, then OTA.
3. Confirm the private-vs-public repo decision before publishing any webpage or OTA binary.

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

- Board: **ESP32 Dev Module** (`esp32:esp32:esp32`) with Partition Scheme **Minimal SPIFFS (min_spiffs)** — 1.9MB per OTA app slot, needed once BLE+WiFi+TLS are in. ESP32 core 3.x or newer. Libraries: Adafruit SH110X, GFX and BusIO (the OLED is an SH1106, not SSD1306).
- The sketch folder must be named `EmotionSync`.
- Nothing in `loop()` may block. Run network work in its own task.
- Never wait for the other robot, and never send on a reaction as a new emotion.
- Keep TLS certificate checks on. Keep Wi-Fi passwords and the pairing key out of Git.
