# EmotionSync: handoff for Claude Code

A pair of cute, rechargeable ESP32 robots that show animated emotions, react to touch and sync over the internet. **Read `PROJECT_HANDOFF.md` first, especially its sections 2 and 11** - it has the full state and the one open bug blocking Phase 2. The full plan is in `docs/master-plan.md`. Message formats for stage 3 onwards are in `docs/feature-plan-and-message-protocol.md`, though Phase 3 (below) superseded its connection/security design - see `PROJECT_HANDOFF.md` section 8.

## State on 2026-12-30

- Stages 1-3 (hardware test, animated face, Wi-Fi/BLE/OTA) **all passed on the real ESP32** (COM4, CH9102 USB chip). OTA confirmed end to end (download, verify, flash, reboot, downgrade guard).
- Phase 2 (a 10-second-hold Settings menu on the OLED) and Phase 3 (bot-to-bot MQTT linking) are both written and compile clean, flashed to the one real robot - **but unconfirmed**: the menu's 10-second hold doesn't reliably open it (open bug, see `PROJECT_HANDOFF.md` section 11), and Phase 3 has no broker configured yet and only one physical robot to test pairing with.
- **The robot's USB connection dropped at the end of the last session** and reconnection wasn't confirmed - check that first.
- Stages 4 to 6 (webpage for drawings/messages, sync and power, shared pet) are designed but not coded.
- The 3D-printed body in `enclosure` is designed but not printed. It comes last.

## Next step

1. Get the robot's USB connection back (see above), then debug the Settings-menu 10-second-hold bug using the `[TOUCH-DBG]` Serial logging already added to `input_manager.h` (`PROJECT_HANDOFF.md` section 11 has the full story).
2. Once the user's CloudAMQP/LavinMQ broker is up, wire its hostname into `mqtt_manager.h`'s TLS root CA (currently borrows `ota_manager.h`'s, unverified for this broker) and test Phase 3 pairing - needs a second robot or a PC script standing in for one.
3. Stage 4 (webpage drawings/messages) is next after Phase 2/3 are confirmed.

This folder is already a Git repository, pushed to https://github.com/adityak1911/Emosync (public). `create-github-repo.cmd` already ran and does not need to run again.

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
- Nothing in `loop()` may block. Run network work in its own FreeRTOS task (see `ota_manager.h`/`mqtt_manager.h` for the pattern).
- Never wait for the other robot, and never send on a reaction as a new emotion.
- Keep TLS certificate checks on. Keep Wi-Fi passwords, the bot password and MQTT broker credentials out of Git - all are only ever in NVS, set over BLE, never compiled in.
