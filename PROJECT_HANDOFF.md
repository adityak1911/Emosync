# EmotionSync: everything done so far

Written on 29 December 2026, last updated 30 December 2026, for any person or AI agent who takes over. It needs no other background. All paths are relative to this Emosync folder.

**If you are an AI agent starting fresh: read section 2 (Status) and section 11 (Current blocker and open work) first.** They say exactly what is confirmed working, what is written but untested, and what to do next.

## 1. What we are building

Two small, cute, rechargeable robots, one blue and one pink with a bow. Each shows an animated face, reacts to touch and has a glowing heart. They sync emotions over the internet, and people can send them drawings and messages from a webpage. The look comes from the user's "LoveLink Bot" picture.

The owner is Shiva. They want short replies, low-cost parts, no paid services, and the hardware and software working before the outer cover.

## 2. Status

| Part | State |
| --- | --- |
| Stage 1: OLED, touch and LED test | **Passed on real hardware** on 2026-12-29: boot, OLED picture, LED heartbeat, short and long touch all confirmed by eye after switching the OLED driver to SH110X |
| Stage 2: animated face | **Passed on real hardware** on 2026-12-29: idle face, blinking, short and long touch reactions all confirmed by eye during the 60-second automated listen. The full interactive test list (typing `0`-`9`, `t`, `b` in the Serial Monitor) has not been run yet |
| Upload script | Finds the ESP32 on COM4. Confirmed working |
| Stage 3: Wi-Fi, BLE setup, OTA | **Passed on real hardware** on 2026-12-30: BLE always-advertising, passkey pairing, multi-network Wi-Fi (save/reconnect), Wi-Fi info + bot password shown on the webpage, and a full OTA update (3.2.0 → 3.2.1) end to end — download, SHA-256 verify, flash, reboot, boot-confirmed-healthy, version-downgrade guard, "Updating firmware" sleepy-face screen. Fully confirmed |
| Phase 2: on-device Settings menu | **Passed on real hardware** on 2026-12-30: a 5-second hold (with an on-screen progress bar after 1.5 s) opens it, and tap navigation, select and exit all work. The earlier 'bug' was not a sensor glitch: the TTP223 held cleanly, but people let go at ~7 s because the face reaction ended and nothing showed the hold was still counting |
| Phase 3: bot-to-bot MQTT link | **Written and compiles; not hardware-tested at all.** No broker is configured yet (CloudAMQP/LavinMQ instance is being set up by the user), and only one physical robot exists to test pairing with. See section 11 |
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

**Flashed and tested on real hardware on 2026-12-29: BLE Wi-Fi setup passed end to end.** Boot confirmed healthy (the rollback self-check). A 5-second hold started setup mode (advertised as `emobotQ`), the phone connected over BLE, wrote the Wi-Fi SSID and password, the robot connected and got an IP, and setup mode turned itself off automatically once Wi-Fi came up. Wi-Fi then briefly dropped and reconnected by itself with no help, proving the retry logic too. The face kept animating throughout; no crash or reboot.

Stage 3 is fully confirmed on real hardware, OTA included. `FIRMWARE_VERSION` in `config.h` is **3.3.0** (bumped from 3.2.1 when Phase 2/3 work started; this has only been direct-flashed for testing, never published as an OTA manifest, so the downgrade guard has not been exercised against it).

### What happened with Phase 2 (settings menu) and Phase 3 (bot linking), 2026-12-30

Both were built in the same session, on top of stage 3:

- **`settings_menu.h`** (new file): a 10-second touch hold opens/closes a Settings screen on the OLED. While open, 1 tap moves the selection down, 2 taps (within `TOUCH_TAP_GROUP_MS`) move it up, 3+ taps select/toggle. Items: Wi-Fi status, ID & password, Forget Wi-Fi, Reset robot, Exit. Forget-Wi-Fi and Reset go through a Yes/Cancel confirm screen first. "Reset robot" calls `SettingsStore::resetAll()` (clears Wi-Fi, bot password, paired-bot info) and reboots.
- **Touch feedback** (item 7 of the original feature list): every touch shows a small dot at the top of the OLED and makes the face glance toward the touch sensor (`FaceAnimation::glanceToward()`), via `TOUCH_DOT_MS`/`TOUCH_GAZE_*` in `config.h`.
- **`mqtt_manager.h`** (new file): connects to an MQTT broker (host/port/user/pass read from NVS, set over BLE - never compiled in) using **PubSubClient** over `WiFiClientSecure` (MQTTS, port 8883). Runs in its own FreeRTOS task like `ota_manager.h`. **Pairing scheme actually implemented is simpler than the original design in section 8 below**: every message is AES-256-GCM-encrypted with a key = SHA-256(the *recipient's own bot password*). Entering a peer's ID+password (on the webpage's new "Link to another bot" card) sends one message to that peer's inbox topic (`emosync/<id>/in`), encrypted with the peer's password; the peer decrypts it with its own password, learns the sender's ID *and* the sender's own password (carried inside the encrypted payload), and stores both - which is enough to pair both directions from one, one-sided action. `settings_store.h` gained `hasBroker()/brokerHost()/brokerPort()/brokerUser()/brokerPass()/setBroker()` and `pairedBotKey()`.
- **Emotion-sync wiring**: a touch (`touch:short`/`touch:long`) is sent to the paired peer over MQTT; the peer plays its own short reaction (curious-then-happy / love-then-happy) - never the exact mirrored expression, per the project's own rule that a reaction is never sent on as a new emotion.
- **BLE**: three new characteristics, `BLE_CHAR_BROKER` (write broker config), `BLE_CHAR_PAIR` (write `{id, password}`), `BLE_CHAR_PAIR_INFO` (read/notify pairing status).
- **Webpage**: new "MQTT broker" and "Link to another bot" cards, so broker credentials and peer ID/password are typed directly into the browser - they never need to pass through Git, the firmware binary, or an AI agent.
- Everything above **compiles clean** (69% flash, 18% RAM) and was flashed to the one real robot. Short/long touch reactions were reconfirmed working on the new build. The Settings menu's 10-second-hold open gesture was not confirmed (see section 11). MQTT/pairing has not been exercised at all - no broker is configured, and there is only one physical robot.

## 4. Next steps

1. **Finish diagnosing the 10-second-hold bug** (section 11) - this blocks finishing Phase 2.
2. Once CloudAMQP/LavinMQ is up (user is setting it up themselves) and its hostname is known: confirm the TLS root CA `mqtt_manager.h` currently borrows from `ota_manager.h` (`GITHUB_PAGES_ROOT_CA`, ISRG Root X1) actually matches the broker's certificate - it may not.
3. Test Phase 3 pairing. Only one physical robot exists, so this needs either a second robot or a PC script that speaks the same MQTT envelope (connects to the same broker, publishes to `emosync/<id>/in` with the right AES-GCM payload) to stand in as "bot 2", as the advisor suggested earlier in the project.
4. `docs\feature-plan-and-message-protocol.md` describes an older design (a public broker, a pairing-link secret key, a 5-second-hold setup mode) that Phase 3's actual implementation has mostly superseded. Needs a correction pass once Phase 3 is confirmed working, so the doc matches the code.
5. Stage 4 (webpage drawings/messages) and the rest of stage 5/6 are still just designed, not coded.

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
- From stage 3 on, the robot ID is **not** `'A'`/`'B'` in `config.h` any more: `settings_store.h` derives a stable 6-digit ID from the chip's own MAC (`ESP.getEfuseMac()`), so both robots run the exact same `.bin` (needed since OTA makes it public) and still never collide. The stage 1/2 `'A'`/`'B'` scheme only applies to those two earlier, simpler sketches.
- The sketch folder must stay named `EmotionSync`.
- The face has ten expressions: neutral, happy, sad, angry, surprised, excited, sleepy, curious, worried and love.
- A tap shows surprised, then happy. A hold of about 1 second shows heart eyes, then happy. A 10-second hold is meant to open the Settings menu (Phase 2) - see section 11 for its current bug.
- In stage 2, type `0` to `9` in the Serial Monitor at 115200 baud for one face, `t` for a tour, or `b` for a blink.

Rules for new code: nothing in `loop()` may block, network work runs in its own FreeRTOS task (see `ota_manager.h` and `mqtt_manager.h` for the pattern), the robot never waits for the other robot, and a reaction is never sent on as a new emotion. Keep TLS certificate checks on, and keep Wi-Fi passwords, the bot password and MQTT broker credentials out of Git - all three are only ever in NVS, set over BLE.

## 8. Design for the later stages

**Note: the Connection and Security bullets below are the original design and no longer match what Phase 3 actually built (section 3/4 above).** Phase 3 uses a user-owned CloudAMQP/LavinMQ broker (not the public `broker.emqx.io`) and derives each message's AES-GCM key from the recipient's own bot password (not a separate pairing-link key). The Topics/Message-fields/Drawings bullets are still just designs for stage 4+, not built yet, and may need to change to match Phase 3's simpler envelope once that's coded.

- ~~**Connection:** both robots and the webpage talk through the free public broker `broker.emqx.io`. Robots use MQTT over TLS on port 8883. The webpage uses secure WebSocket on port 8084, path `/mqtt`.~~ Superseded: see Phase 3 in section 3.
- ~~**Security:** the pairing link holds a secret key after the `#`. Messages are encrypted with AES-GCM, and robots ignore anything made without the key.~~ Superseded: see Phase 3 in section 3.
- **Topics:** a random project name, then `botA` or `botB`, then `status`, `mood`, `pet`, `event`, `ack`, `drawing`, `message`, `command` or `settings`. All use QoS 1. (Phase 3 instead uses one inbox topic per robot ID, `emosync/<id>/in`; PubSubClient as used only supports QoS 0 publishes in practice.)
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
| `firmware\stage3\EmotionSync\settings_menu.h` | Phase 2: the on-device Settings menu |
| `firmware\stage3\EmotionSync\mqtt_manager.h` | Phase 3: the MQTT bot-to-bot link |
| `webpage\index.html` | Setup page over Web Bluetooth: Wi-Fi, firmware update, MQTT broker and bot-linking cards. A copy lives on the `gh-pages` branch for GitHub Pages hosting and must be synced by hand (`git show main:webpage/index.html > index.html` while on `gh-pages`) |

`README.md` and the original parts of `docs` were written earlier. Where they differ from this file, this file is newer.

## 11. Current blocker and open work (as of 2026-12-30)

**Phase 2 is done** (see section 2). `TOUCH_MENU_MS` is now 5000 and `TOUCH_HOLD_GRACE_MS` was shown by `[TOUCH-DBG]` logs to be unnecessary (no dropouts seen); the debug logging and grace window are still in `input_manager.h` and can be removed. The robot is on **COM6** now (was COM4); `flash-robot.ps1` auto-detects the port.

**Next: Phase 3.** Get the user's CloudAMQP/LavinMQ hostname (never the password: it goes in over BLE/webpage), check `mqtt_manager.h`'s TLS root CA matches that broker, then test pairing with a second robot or a PC script standing in for one.


## 12. Current state (2026-12-31) - supersedes the stale parts of sections 2, 4, 11

**Working on real hardware:** two robots linked over the internet through a CloudAMQP (LavinMQ) broker, each on its own Wi-Fi. Robot 1 (OLED, id 398819, COM6) and robot 2 (headless test board, no OLED or touch pad, id 670836, COM3). Same firmware on both. Pairing survives reboots.

**Setup flow (webpage over Web Bluetooth, hosted on GitHub Pages):** connect to the bot, pick a scanned Wi-Fi and type its password, fill the MQTT broker card (host, port 8883, username in the form `vhost:username`, password; the page can remember it in the browser's own storage), copy each bot's *connection code* (`id-password`) and paste the other bot's code into the Link card. A browser cannot read the phone's current SSID, so the robot scans and you pick.

**Controls:** tap(s) react; 3 taps (unpaired) cycle emotions; paired: 1/2/3 taps send heart/miss/kiss, 4+ cycle emotion; long touch (0.8 s) shows the Cuddle face and sends a hug. A push button between **GPIO14 and 3V3** opens/closes Settings; inside, 1 tap = down, 2 taps = up, long touch = select (delete in the message viewer). Idle 120 s = sleepy face.

**Features:** love codes, heartbeat LED (partner online/offline), Together Mode, mood sharing, dance, goodnight, secret-message inbox, special days (needs Wi-Fi clock), and scribbles/photos (see section 13).

**Gotchas found this session:**
- MQTT TLS needed (a) waiting for NTP before connecting (cert dates are checked) and (b) connecting the secure socket to the broker's IPv4 address; letting the library resolve it picked an IPv6 address that phone hotspots black-hole. LavinMQ wants the username as `vhost:username`.
- Headless boards confirm their OTA boot after 30 s (no OLED to wait for).
- Serial test hooks: `!<event>` pretends the partner sent it; `><event>` really sends it to the partner (e.g. `>love:heart`, `>draw:<344 base64 chars>`); `@dates MM-DD MM-DD Name tz`, `@today YYYY-MM-DD`.
- The broker password was pasted in a chat: rotate it in CloudAMQP, then re-enter it on each bot.

**Not done:** the 3D-printed body; sound; confirming Together Mode and all OLED visuals by eye on both bots; Stage 5/6 ideas. `docs/feature-plan-and-message-protocol.md` is out of date versus the real design.

## 13. Added 2027-01-01

**Full-screen pictures.** The webpage canvas is 128x64 (the OLED's real size), 1024 bytes, 8 pixels per byte, MSB = left. It goes to the bot in four BLE writes of `drawp:<i>:4:` + 342 base64 characters; the bot joins them and sends one `draw2:` + 1368 base64 characters to the partner (about 1.9 KB once encrypted, so the MQTT buffer is 2560 bytes). The partner shows it pixel-for-pixel for 20 s. The old 64x32 `draw:` format is still accepted. Photos: choose a photo, drag/zoom inside a fixed 2:1 frame (crop step), "Use this crop" stretches contrast and dithers it (Floyd-Steinberg) into the canvas, then Send. Pen is 2 px.

**Setup page extras.** A round green tick / red cross appears beside each action button (Add and connect waits until the robot is really online). The page resets itself when the Bluetooth link drops (4 s poll plus a 4 s BLE supervision timeout on the bot).

**Bluetooth name = owner name.** The "Your name" field (Special days card) also sets the name: `<name> emobot`; with no name it is `emoBot<ID>`. It applies the next time the bot advertises; Android may cache the old name.

**Reset robot / Forget Wi-Fi.** Reset erases settings and every Bluetooth bond (`NimBLEDevice::deleteAllBonds()`), so each device must enter a new passkey; it also changes the bot password, so the partner must be re-linked **both ways** (paste each bot's new code into the other). After a one-way re-link the logs show `decrypt failed` on one bot and nothing arriving on the other. Forget Wi-Fi now drops the live connection at once ("Wi-Fi forgotten").

**Broker login in the firmware (optional).** Copy `firmware/stage3/EmotionSync/broker_secrets.example.h` to `broker_secrets.h` (ignored by Git) and fill it in; a bot uses it whenever no broker was saved over Bluetooth. A broker saved from the page overrides it. Never publish an OTA image built with that file.

**LED and vibration patterns** (`led_manager.h`, table in `hapticPattern()`): each emotion/event plays an LED pattern on GPIO26 and a vibration pattern on **GPIO25** (transistor + flyback diode; nothing happens if no motor is fitted). Triggers: partner love codes, moods, messages, drawings, dance, goodnight, partner coming online, and this bot's own face changes. The normal heartbeat resumes afterwards. Sleepy is deliberately not triggered by the face (it would cut off Goodnight). Not yet checked by eye or by hand.

**Startup splash.** A laddoo picture shows for 3 s on power-up. Dance shows music notes and says "Dancing solo" when the partner is unreachable.

**Verified on hardware:** bot-to-bot hearts both ways after re-linking, and a full-screen picture bot 1 to bot 2 (log line `Partner sent a full-screen drawing`). **Not verified:** the page's four-chunk upload on a real phone, photo crop by touch, the haptic patterns, the laddoo and dance visuals.

**LED while starting / connecting (2027-01-02).** After power-up the LED glows steadily (`LedMode::Starting`) until the bot reaches the broker, for at most 60 s (`STARTUP_GLOW_MS`, so a bot with no Wi-Fi saved does not glow forever). When the broker connects it blinks three times quickly (`Haptic::Connected`). After that: partner online = heartbeat, partner offline = slow breath, as before. Compiled, but not yet flashed or seen on the LED.

**Automatic OTA (firmware 3.4.0).** 90 s after boot, then every 6 h, a bot on Wi-Fi fetches `https://adityak1911.github.io/Emosync/manifest.json` (ISRG Root X1 pinned, TLS needs the NTP clock) and, if its version is strictly newer than `FIRMWARE_VERSION`, downloads, SHA-256 checks and installs it, then reboots (existing rollback after 3 failed boots still applies). It skips the check while Bluetooth is connected, the menu is open or an update is running. To release: bump `FIRMWARE_VERSION` in `config.h`, then run `.\publish-firmware.ps1` from the repo root; it builds from a temporary copy **without `broker_secrets.h`** (the .bin is public), copies `firmware-<version>.bin` and a new `manifest.json` to the `gh-pages` branch and pushes. Bots need one cable flash of 3.4.0 (or the page's "Check for update" button) before they update themselves. Not yet released or tested on hardware.

**Build stamp and Update firmware menu item.** Every compile is stamped with `FIRMWARE_BUILD` (`__DATE__ __TIME__`, config.h): it is printed at boot (`[BOOT] Build ...`), shown as "Current version" on the setup page (`3.4.0 (build Jan  2 2027 14:05:33)`) and on Settings > **Version**. Settings > **Update firmware** runs the same check as the automatic one (needs Wi-Fi): captions "Checking update", then "Up to date 3.4.0", "Update check failed", or the updating screen and a reboot. Menu order: Wi-Fi status, ID & password, Messages, Special days, Share mood, Dance together, Goodnight, Update firmware, Version, Forget Wi-Fi, Reset robot, Exit. Compiled, not yet flashed or tried on the OLED.

**Pomodoro (2027-01-03).** Settings > **Pomodoro** asks for 15, 25 or 50 minutes (25 preselected) and starts a focus timer (`pomodoro.h`). While it runs the screen shows: alone, one big round smiling clock with `mm:ss`, "FOCUS" and a progress bar; linked and the partner also running, two clocks holding hands with a heart and a timer under each; if the partner quits while we carry on, the partner's clock pats ours ("stopped"). Linked: starting sends `pomo:start:<minutes>` and the partner starts the same length; stopping sends `pomo:stop`. The menu item becomes **Stop Pomodoro** while running and asks twice ("Are you sure to quit Pomodoro?" then "Do you want to stop Pomodoro?", Cancel preselected both times). Love codes (heart/miss/kiss/hug) still work and show over the clock. While a Pomodoro runs, text, scribbles and photos are refused: the bot ignores incoming `msg:`/`draw:`/`draw2:` and the Bluetooth message path does not send them (the setup page still shows its tick). The bot never falls asleep during a Pomodoro. When the timer ends: "Pomodoro done!", Happy face and LED/vibration pattern. Menu order now: Wi-Fi status, ID & password, Messages, Special days, Share mood, Dance together, Goodnight, Pomodoro, Update firmware, Version, Forget Wi-Fi, Reset robot, Exit. Compiled; not yet flashed or seen on the OLED.

**Partner-online blush.** While the partner is online (`linked()`) and the bot is awake, three slanted blush lines fade in and out on each cheek (0 to 3 lines over 4 s) on the normal face screen only (`drawPartnerBlush()`). Chosen from three mockups (blush, heart, dot). Positions are estimates from the mockup (left x 19-35, right x 93-109, y 40-45); check against the real faces and adjust. Compiled, not yet seen on the OLED.

**Setup page redesign (2027-01-03).** The page is now three tabs after connecting (Home: your bot, link, firmware; Send: draw/photo, message; Setup: Wi-Fi, broker, special days) with a sticky live bar showing the bot name, a Partner online/offline chip, a Wi-Fi chip and a Disconnect button. The Send tab says whether the partner is online (drawings, photos and messages are only delivered while the partner is online). Lag fixes: removed backdrop blur, fixed background and per-card animations; one `getCharacteristics()` call and pipelined reads on connect. Live updates: the bot notifies pair info on every change and now adds a heartbeat field (`hb`, changes every 3 s), so the page only polls with a read if it has heard nothing for 3.5 s (old firmware still works, with polling). MQTT keepalive is 6 s, so a partner that loses power shows offline in about 9 s. Needs the new firmware flashed for the heartbeat and the faster offline detection.
