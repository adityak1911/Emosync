# EmotionSync: everything done so far

Written on 29 December 2026 for any person or AI agent who takes over. It needs no other background. All paths are relative to this Emosync folder.

## 1. What we are building

Two small, cute, rechargeable robots, one blue and one pink with a bow. Each shows an animated face, reacts to touch and has a glowing heart. They sync emotions over the internet, and people can send them drawings and messages from a webpage. The look comes from the user's "LoveLink Bot" picture.

The owner is Shiva. They want short replies, low-cost parts, no paid services, and the hardware and software working before the outer cover.

## 2. Status

| Part | State |
| --- | --- |
| Stage 1: OLED, touch and LED test | **Passed on real hardware** on 2026-12-29: boot, OLED picture, LED heartbeat, short and long touch all confirmed by eye after switching the OLED driver to SH110X |
| Stage 2: animated face | **Passed on real hardware** on 2026-12-29: idle face, blinking, short and long touch reactions all confirmed by eye during the 60-second automated listen. The full interactive test list (typing `0`-`9`, `t`, `b` in the Serial Monitor) has not been run yet |
| Upload script | Finds the ESP32 on COM4. Confirmed working |
| Stage 3: Wi-Fi, BLE setup, OTA and secure messages | **BLE Wi-Fi setup passed on real hardware** on 2026-12-29: connect, set Wi-Fi, auto-reconnect after a drop. OTA itself not yet exercised (no update has been attempted). MQTT/secure messages between robots not started |
| Stage 4: webpage for drawings and messages | Designed, not coded |
| Stage 5: emotional sync, buzzer, battery | Designed, not coded or built |
| Stage 6: shared pet and reminders | Designed, not coded |
| 3D-printed body | Designed, not printed |
| GitHub repo "Emosync" | **Public** (Shiva's choice, 2026-12-29), so GitHub Pages and OTA files can live in this repo. jenybhatt's collaborator invite is confirmed accepted |

## 3. What happened with stage 1

The ESP32 is on **COM4** and uses a CH9102 USB chip. The first run looked for COM3 and stopped; the script now finds the port by itself.

The first successful upload passed every automated check (boot, OLED answered, short and long touch) but the OLED picture was unclear. The OLED turned out to be an SH1106 clone sold as "0.96 inch SSD1306"; the firmware was using the SSD1306 driver, which sends commands that panel doesn't fully support. Switching `display_manager.h` in both stage 1 and stage 2 to the Adafruit SH110X/SH1106G driver fixed it. Re-flashed and re-tested: boot, OLED (clean picture), LED heartbeat, short touch and long touch all confirmed on the real robot on 2026-12-29. Pushed to GitHub.

### What happened with stage 2

The first flash attempt found no ESP32 (it had come unplugged). After reconnecting, it uploaded and ran cleanly: boot, OLED, idle face animation, blinking and touch reactions ("surprised, then happy" on a tap, "love, then happy" on a hold) all showed correctly during the 60-second listen. The full ten-expression tour (typing `t`) still needs a Serial Monitor session, since the flash script only listens, it cannot send keystrokes.

### What happened with stage 3

A probe build (BLE + Wi-Fi + TLS + the display driver, no feature code) used 95% of the DOIT DevKit V1 board's 1.25MB OTA app slot — too tight for the real code on top. That board definition has no partition-scheme option. Switched to the generic **ESP32 Dev Module** board with **Partition Scheme: Minimal SPIFFS (min_spiffs)**, which gives 1.9MB per OTA slot; the same probe then used 63%. `flash-robot.ps1` and all docs now use this board/scheme.

`firmware/stage3/EmotionSync` is written and compiles clean (68% of 1.9MB, 18% RAM): `settings_store.h` (robot ID + Wi-Fi creds in NVS, never compiled in), `wifi_manager.h` (non-blocking STA connect/retry), `ble_manager.h` (the setup service, matching `webpage/index.html`'s UUIDs exactly, passkey pairing via the OLED), `ota_manager.h` (HTTPS download, SHA-256 verified before anything is switched, plus a manual boot-counter rollback since Arduino-ESP32 doesn't enable the IDF's automatic rollback by default). A 5-second touch hold enters setup mode; the OLED swaps to a dedicated setup screen with the passkey and live status.

**Flashed and tested on real hardware on 2026-12-29: BLE Wi-Fi setup passed end to end.** Boot confirmed healthy (the rollback self-check). A 5-second hold started setup mode (advertised as `emobotQ`), the phone connected over BLE, wrote the SSID ("<redacted home Wi-Fi SSID>") and password, the robot connected and got an IP, and setup mode turned itself off automatically once Wi-Fi came up. Wi-Fi then briefly dropped and reconnected by itself with no help, proving the retry logic too. The face kept animating throughout; no crash or reboot.

Still needed before stage 3 is fully confirmed: a wrong password shows an error and allows retry, reboot reconnects by itself from a cold boot, and an actual OTA update (built as a second `.bin`) to confirm the download+verify+rollback path, which has not been exercised yet.

## 4. Next steps

1. Check flash size headroom before adding BLE, Wi-Fi and TLS to one firmware image; switch the partition scheme to `min_spiffs` if needed, so OTA still has two app slots.
2. Build stage 3: move `ROBOT_ID`, the Wi-Fi SSID and password into NVS (never compiled into the `.bin`, since OTA makes it public) with a BLE setup mode, encrypted pairing with a passkey shown on the OLED, and a Web Bluetooth setup page (Android/desktop Chrome only; no iOS Safari support, confirmed acceptable).
3. Fix the OTA design before building it: rollback is not automatic in Arduino-ESP32 without calling `esp_ota_mark_app_valid_cancel_rollback()` after a health check, so "cannot brick the robot" does not hold yet.
4. The repo is now public, so host the webpage, OTA manifest and `.bin` right here (e.g. GitHub Pages) rather than a separate repo. Nothing secret (Wi-Fi password, pairing key) may ever be committed, since the whole history is now visible to anyone.

## 5. Hardware

Shiva has parts for one robot: an ESP32 DevKit, a 0.96 inch SSD1306 OLED (128 x 64) and a TTP223B touch sensor. It is not confirmed whether they have the LED and 220 ohm resistor. The robot can be tested without them.

| Part | Pin | ESP32 |
| --- | --- | --- |
| OLED | VCC | 3V3 |
| OLED | GND | GND |
| OLED | SDA | D21 |
| OLED | SCL | D22 |
| Touch sensor | VCC | 3V3 |
| Touch sensor | GND | GND |
| Touch sensor | I/O | D27 |
| LED | Long leg, through 220 ohm | D26 |
| LED | Short leg | GND |

Reserved for later: D25 for a push button and D34 for battery sensing.

**Warning:** some OLED boards swap VCC and GND. Follow the printed labels, because reversed power can destroy the display. Connect nothing to VIN for now.

## 6. Decisions

Made by Shiva:

- Build one robot first. It must work fully alone, and sync by itself when a second one is connected.
- Only people with the pairing link can send to the robots, and messages are encrypted.
- Use a cheaper charger than the BQ24074.
- Confirm each stage on real hardware before the next one. Stage 2 was written early so both can be tested together.
- The GitHub user jenybhatt should get admin access.

Proposed by Claude, not confirmed by Shiva:

- Keep the ESP32 DevKit V1 instead of the picture's ESP32-C3.
- Light the heart with an ordinary 5 mm LED behind a heart-shaped window.
- Use a TP4056 charger, two 1N5817 diodes as the power path, a TPS61023 5 V boost board and a 2000 mAh LiPo. The three main parts cost about 435 rupees per robot at listed prices.
- Keep the GitHub repo private. Free GitHub Pages hosting for the webpage would need it public.

On GitHub, a personal repo cannot have a second admin. jenybhatt can be a collaborator there, or a full admin if the repo belongs to a GitHub organization.

## 7. Firmware

- Arduino C++, board **ESP32 Dev Module** (`esp32:esp32:esp32`), Partition Scheme **min_spiffs** (1.9MB per OTA app slot — the DOIT DevKit V1 board definition used for stages 1-2 has no partition-scheme option and only gives 1.25MB, too small once BLE+WiFi+TLS are added for stage 3). ESP32 core 3.x or newer.
- Libraries: Adafruit SH110X, Adafruit GFX and Adafruit BusIO. (The OLED is an SH1106 clone sold as "0.96 inch SSD1306"; driving it with the SSD1306 library gave unclear/garbled pixels.)
- `ROBOT_ID` in `config.h` is `'A'` or `'B'`. Everything else is the same on both robots.
- The sketch folder must stay named `EmotionSync`.
- The face has ten expressions: neutral, happy, sad, angry, surprised, excited, sleepy, curious, worried and love.
- A tap shows surprised, then happy. A hold of about 1 second shows heart eyes, then happy.
- In stage 2, type `0` to `9` in the Serial Monitor at 115200 baud for one face, `t` for a tour, or `b` for a blink.

Rules for new code: nothing in `loop()` may block, network work runs in its own task, the robot never waits for the other robot, and a reaction is never sent on as a new emotion. Keep TLS certificate checks on, and keep Wi-Fi passwords and the pairing key out of Git.

## 8. Design for the later stages

- **Connection:** both robots and the webpage talk through the free public broker `broker.emqx.io`. Robots use MQTT over TLS on port 8883. The webpage uses secure WebSocket on port 8084, path `/mqtt`.
- **Security:** the pairing link holds a secret key after the `#`. Messages are encrypted with AES-GCM, and robots ignore anything made without the key.
- **Topics:** a random project name, then `botA` or `botB`, then `status`, `mood`, `pet`, `event`, `ack`, `drawing`, `message`, `command` or `settings`. All use QoS 1.
- **Message fields:** `v`, `id`, `from`, `to`, `session`, `seq`, `ts`, `type` and `data`. Everything except `v` is encrypted. Robots reject messages over 3,072 bytes.
- **Drawings:** 128 x 64 pixels, exactly 1,024 bytes once decoded, shown for 5 seconds. Text and emoji are turned into the same kind of picture by the webpage and shown for 8 seconds.
- **Webpage:** plain HTML, CSS and JavaScript with MQTT.js, hosted on GitHub Pages. It says "shown" only after the robot confirms.
- **Low battery:** warn at 3.5 V. At 3.3 V for 10 seconds, turn everything off and sleep.
- **Over-the-air updates:** a `command` message with the pairing key (`data.action = "update"`) carries a version, URL and SHA-256 checksum. The robot downloads over HTTPS to the inactive flash partition, checks the hash, then switches; the ESP32's rollback feature undoes a bad update automatically. Needs a public place to host the `.bin`, which depends on the still-open private-vs-public repo choice. Designed in `docs\master-plan.md` section 6 and `docs\feature-plan-and-message-protocol.md`; not coded yet.

## 9. Power and body

- The power circuit is a design checked against datasheets, not built. Follow the wiring, safety rules and eight tests in `docs\power-system-design.md`. Never join the charger's B- to any other ground.
- Before buying the battery, ask the seller for its maximum charge current (1 A or more is needed), cut-off voltage and connector.
- The body is 101 mm tall, 90 mm wide and 66 mm deep. The sizes of the battery, charger, boost board, switch and touch sensor are estimates. Measure them, then print `visor`, `chassis` and `base` first. Do not print the head before that check. Details are in `enclosure\PRINT_AND_ASSEMBLY.md`.

## 10. Files

| Path | What it is |
| --- | --- |
| `CLAUDE.md` | Short version of this file, which Claude Code reads automatically |
| `flash-robot.cmd`, `flash-robot.ps1` | Upload and test script |
| `create-github-repo.cmd` | Creates the GitHub repo and invites jenybhatt |
| `firmware\stage1\EmotionSync` | Hardware test code |
| `firmware\stage2\EmotionSync` | Animated face code |
| `firmware\tests` | Tests that run on a PC |
| `docs\master-plan.md` | Full plan and architecture |
| `docs\feature-plan-and-message-protocol.md` | Message formats for stage 3 onwards |
| `docs\stage1-wiring-upload-test.md` | Stage 1 guide with troubleshooting |
| `docs\stage2-animated-face.md` | Stage 2 guide |
| `docs\power-system-design.md` | Power circuit, parts list, calculations and sources |
| `enclosure` | Body print files, pictures and assembly steps |
| `logs` | Results of each upload, created by the script |

`README.md` and the original parts of `docs` were written earlier. Where they differ from this file, this file is newer.
