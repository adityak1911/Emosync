# EmotionSync

Two cute, rechargeable ESP32 robots with animated OLED faces that react to touch and sync their mood with each other over the internet. People can send them drawings and messages from a phone, and each robot's Wi-Fi can be set up over Bluetooth, with firmware updates delivered over the air.

![The ten expressions](firmware/stage2/expressions.png)

## Status

| Stage | Adds | State |
| --- | --- | --- |
| 1. Prototype | ESP32, OLED, touch sensor, LED | **Passed on real hardware** |
| 2. Animated face | Ten expressions, touch reactions | **Passed on real hardware** |
| 3. Wi-Fi, BLE setup, OTA, secure messages | Internet link between the two robots, Bluetooth Wi-Fi setup, over-the-air updates | Designed, not coded |
| 4. Webpage | Drawings and messages from a phone | Designed, not coded |
| 5. Sync and power | Mood sync, buzzer, rechargeable battery | Designed, not coded |
| 6. Together | Shared virtual pet, reminders | Designed, not coded |

The full design, including the message protocol and the Bluetooth setup page's exact UUIDs, is in [`docs/master-plan.md`](docs/master-plan.md) and [`docs/feature-plan-and-message-protocol.md`](docs/feature-plan-and-message-protocol.md). [`PROJECT_HANDOFF.md`](PROJECT_HANDOFF.md) tracks what is done right now and what's next.

## Hardware you need

One robot needs:

- ESP32 DevKit V1 (ESP32-WROOM-32)
- 0.96" OLED, 128×64, I2C (sold as "SSD1306" but most of these are actually **SH1106** — see [Troubleshooting](#troubleshooting))
- TTP223B touch sensor
- A 5 mm LED and a 220 Ω resistor

| Part | ESP32 pin |
| --- | --- |
| OLED SDA, SCL | D21, D22 |
| Touch sensor output | D27 |
| LED, long leg through 220 Ω | D26 |
| OLED and touch VCC, GND | 3V3, GND |

Check the OLED's printed VCC/GND labels before wiring — some boards swap them, and reversed power can destroy the display. Leave VIN disconnected until the battery stage.

## Setup

1. Install [Arduino IDE 2](https://www.arduino.cc/en/software).
2. In **File > Preferences**, add this board manager URL: `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
3. In **Boards Manager**, install **esp32 by Espressif Systems**, 3.x or newer.
4. In **Manage Libraries**, install **Adafruit SH110X** and choose **Install all** (adds Adafruit GFX and BusIO).
5. Open `firmware/stage1/EmotionSync/EmotionSync.ino`. Keep the folder named `EmotionSync` — the Arduino IDE requires it to match the `.ino` file.
6. Board: **ESP32 Dev Module**, with **Tools > Partition Scheme > Minimal SPIFFS (min_spiffs)** (needed from stage 3 on, for BLE+Wi-Fi+TLS headroom). Pick your port, then **Upload**. If it waits at `Connecting....`, hold the **BOOT** button.
7. Open the **Serial Monitor** at **115200 baud** and press **EN** to restart the board.

Or, on Windows, run `.\flash-robot.cmd 1` (or `2` for the animated face) from a terminal in this folder — it installs what's missing, uploads, and reads the serial output for you into `logs\`.

Detailed wiring and a troubleshooting table: [`docs/stage1-wiring-upload-test.md`](docs/stage1-wiring-upload-test.md), [`docs/stage2-animated-face.md`](docs/stage2-animated-face.md).

### Bluetooth Wi-Fi setup and OTA (planned, stage 3)

Once coded, Wi-Fi is configured from a phone over Bluetooth — no app install needed. The setup page is published at **https://adityak1911.github.io/Emosync/** (works on Android/desktop Chrome; Web Bluetooth isn't supported on iOS Safari). Source: [`webpage/`](webpage/).

## Troubleshooting

**OLED shows garbled or unclear pixels:** your board is very likely an SH1106 clone sold as "SSD1306". Use the **Adafruit SH110X** library, not Adafruit SSD1306 (step 4 above already does this). More fixes: [`docs/stage1-wiring-upload-test.md`](docs/stage1-wiring-upload-test.md#troubleshooting).

## Repository layout

| Path | Contents |
| --- | --- |
| `firmware/stage1/EmotionSync` | Hardware test sketch |
| `firmware/stage2/EmotionSync` | Animated face sketch |
| `firmware/tests` | PC-run tests for the touch, LED and display logic |
| `webpage/` | Bluetooth Wi-Fi setup + OTA page, published via GitHub Pages |
| `docs/` | Design docs, wiring guides, power system design |
| `enclosure/` | 3D-printable body files and assembly steps |
| `flash-robot.cmd`, `flash-robot.ps1` | One-command build, upload and serial-log capture (Windows) |

## Contributing

Issues and pull requests are welcome — wiring fixes, firmware improvements, or help with the webpage and later stages. Please open an issue first for anything beyond a small fix, since several later stages are still only designed, not built.

## License

[MIT](LICENSE).
