# EmotionSync feature plan and message protocol

Dec 29, 2026 · @Shiva

Every feature in the LoveLink picture fits on the ESP32 DevKit V1. Most join the stages already planned, and the shared pet and reminders become a new stage 6. This is a proposal: no code beyond stage 2 has been written.

## Features by stage

| Stage | From the original spec | Added from the picture | New parts |
| --- | --- | --- | --- |
| 1. Prototype | OLED, touch, LED |  |  |
| 2. Face | Ten expressions, blinking | Blush marks and thinner arched eyes |  |
| 3. Internet link | MQTT over TLS, reconnection | Online heartbeat; your time and their time; over-the-air firmware updates |  |
| 4. Webpage | Drawings, connection status | Text, emoji and heart messages |  |
| 5. Emotional sync | Mood reactions between robots | Touch glow on the other robot; busy, studying and similar moods; buzzer | Buzzer, transistor |
| 6. Together (new) |  | Shared pet; reminders for birthdays and anniversaries | Push button (GPIO 25, already in the spec) |

Battery power and the 3D-printed body continue alongside and join when both robots are assembled.

## How each added feature works

- **Online heartbeat:** a small heart beats in a corner of the screen while the other robot is connected. If that robot drops off, the broker announces it and the heart turns to an outline.
- **Two clocks:** the robots need the correct time anyway to check TLS certificates. Each robot also sends its time zone, so the other can show “their time”.
- **Messages:** the webpage turns the text or emoji into a 128 × 64 picture before sending. Any language and any emoji then works, with no extra fonts on the robot. Messages stay for 8 seconds; drawings keep the 5 seconds in the spec.
- **Moods:** the webpage sets free, busy, studying, working or sleeping. This is stored apart from the emotion, so a studying robot can still be happy. Busy, studying and sleeping also mute the buzzer.
- **Shared pet:** each robot counts the care it has given, and both work out the same pet from the two counts. No server is needed, and the pet keeps working if one robot is offline.
- **Reminders:** the webpage sends up to eight dates to a robot, which keeps them in its own memory and shows them on the day, even offline.
- **Push button:** steps through face, clock and pet. A touch still gives affection.
- **Over-the-air updates:** a `command` message with `data.action = "update"` carries a version, a download URL and a SHA-256 checksum. The robot fetches the file over HTTPS, verifies the checksum, writes it to the inactive flash partition and only switches to it after the check passes. The ESP32's own rollback feature reverts to the previous firmware if the new one fails to boot, so a bad file cannot brick the robot. Like every command, it needs the pairing key, and it never starts by itself from a mood or a touch.
- **BLE Wi-Fi setup:** a 5-second touch hold starts BLE advertising for setup only (it stops once Wi-Fi connects or after a timeout). The advertised device name is `emobot` plus one random character, picked fresh each time setup mode starts, so two robots nearby don't show the same name in the phone's pairing list. The page in `webpage/index.html` is the client, and filters by service UUID, not by name, so it works regardless of which random character shows up. Service and characteristic UUIDs (placeholders until `ble_manager.h` is coded, but the page already uses these, so firmware must match exactly):
- **Setup screen:** while BLE setup mode is active, the OLED replaces the normal face with a distinct setup icon (not one of the ten emotions), and the bottom row of the screen always shows one line of status text: `Pairing...`, then the passkey once a phone starts pairing, then `Connecting to Wi-Fi...`, then `Connected` or `Wi-Fi failed, retry`. The normal face and touch reactions return once setup mode ends.

  | Characteristic | UUID | Access | Carries |
  | --- | --- | --- | --- |
  | Setup service | `7e1a0001-9c3e-4a2d-8f1b-c4d5e6f7a8b9` | — | — |
  | Wi-Fi scan list | `7e1a0002-9c3e-4a2d-8f1b-c4d5e6f7a8b9` | Read | JSON array of nearby SSIDs |
  | SSID | `7e1a0003-9c3e-4a2d-8f1b-c4d5e6f7a8b9` | Write | Writing this starts the connection attempt; write robot ID and password first |
  | Password | `7e1a0004-9c3e-4a2d-8f1b-c4d5e6f7a8b9` | Write only | Never readable back |
  | Robot ID | `7e1a0005-9c3e-4a2d-8f1b-c4d5e6f7a8b9` | Read/write | `A` or `B` |
  | Status | `7e1a0006-9c3e-4a2d-8f1b-c4d5e6f7a8b9` | Notify | `idle`, `connecting`, `connected`, or `failed: <reason>` |
  | Firmware version | `7e1a0007-9c3e-4a2d-8f1b-c4d5e6f7a8b9` | Read | Same string as `status`'s firmware version field |
  | Update command | `7e1a0008-9c3e-4a2d-8f1b-c4d5e6f7a8b9` | Write | The same `{version,url,sha256}` object as the MQTT `update` command |
  | Wi-Fi info | `7e1a0009-9c3e-4a2d-8f1b-c4d5e6f7a8b9` | Read/notify | `{ssid,connected,ip,robotId}` — the webpage's device-details panel |

  Pairing must require the passkey shown on the OLED (not "just works" mode), so a stranger nearby cannot read or set the Wi-Fi password.

## Differences from the picture

| Picture | Plan | Why |
| --- | --- | --- |
| ESP32-C3 | ESP32 DevKit V1 | It is in the spec and runs everything here |
| WS2812B heart light | Ordinary LED behind a heart-shaped window | The spec asks for an ordinary LED. A 5 V WS2812B also [needs a data signal of at least 3.5 V](https://cdn.shopify.com/s/files/1/0174/1800/files/WS2812B-LED-datasheet.pdf), above the ESP32’s 3.3 V |
| Blue and pink faces | One screen colour per OLED | The SSD1306 is monochrome. Tinted film over a white OLED is an option to try |
| Active buzzer | Passive buzzer | It can play short tunes; an active buzzer only beeps |

Blue and pink LEDs need [about 3.0 to 3.4 V](https://cdn.shopify.com/s/files/1/0174/1800/files/WS2812B-LED-datasheet.pdf) for their blue element, so a 3.3 V pin lights them weakly. In the finished robot, GPIO 26 should switch them from 5 V through a transistor. The exact circuit comes with that stage.

## Who can send

The free EMQX broker states that [all messages are visible to other users](https://emqx.com/en/mqtt/public-mqtt5-broker). That was acceptable for drawings, but private messages and birthdays need protection.

Only people with the pairing link can send. The link holds a secret key that both robots and your phones share, and every message is encrypted with AES-GCM. Robots ignore anything made without the key. The key sits after the `#` in the link, a part that browsers do not send to the website’s server. Anyone who receives the link can send, so it must be shared with care.

## Topics

Each topic has one kind of writer. All use QoS 1, and all start with the project’s random namespace followed by `botA` or `botB`.

| Topic | Written by | Kept by the broker | Carries |
| --- | --- | --- | --- |
| `status` | That robot | Yes | Online or offline, battery, time zone, firmware version |
| `mood` | That robot | Yes | Emotion and activity (busy, studying) |
| `pet` | That robot | Yes | Its care counts |
| `event` | That robot | No | Touches |
| `ack` | That robot | No | ID of a received message and the result: shown, rejected or too old |
| `drawing` | Webpage | No | 128 × 64 picture, shown for 5 seconds |
| `message` | Webpage | No | 128 × 64 picture, shown for 8 seconds |
| `command` | Webpage | No | Set activity, feed or play with the pet, or start a firmware update |
| `settings` | Webpage | No | Reminder dates, time zone, mute |

The webpage says “sent” when the broker accepts a message, and “shown” only after the robot’s `ack`.

## Message format

Every message is JSON with the same outer fields, and unknown fields are ignored, so later features do not break earlier ones.

| Field | Meaning |
| --- | --- |
| `v` | Protocol version, starting at 1 |
| `id` | Unique message ID, used for duplicates and `ack` |
| `from`, `to` | `botA`, `botB` or a webpage ID. A robot rejects anything not addressed to it |
| `session`, `seq` | Random ID made at each start, plus a counter. Lower or repeated counts are rejected |
| `ts` | Time sent. Events, drawings, messages and commands expire |
| `type` | Same word as the topic |
| `data` | The content |

With a pairing key, everything except `v` is encrypted. A drawing is then about 2,105 bytes instead of 1,535, so the robot reserves 3,072 bytes for incoming messages and rejects anything larger.

## Known limits

- A robot that is off misses drawings and messages. The webpage shows them as not confirmed and offers to send again.
- The public broker gives no guarantee of uptime, and it is offered for [learning, testing and prototyping](https://www.emqx.com/en/mqtt).
- Encryption hides what is sent, not that something was sent.
- Firmware updates are downloaded over plain HTTPS, not through the broker, so they need a public place to host the `.bin` file. That depends on the still-open choice between a private and a public GitHub repo.
