# EmotionSync master plan and architecture

Dec 29, 2026 · @Shiva

## 1. Overview

EmotionSync is a pair of cute, rechargeable robots, one blue and one pink, that show animated emotions and react to each other over the internet. People can also send them drawings and messages from a webpage.

The code for stages 1 and 2 is written but has not run on a real ESP32. **The next step is to build one robot on a breadboard and run the stage 1 tests in section 9.** The internet code starts after both stages pass.

Parts in hand, counted as one of each: ESP32 dev kit, 0.96 inch OLED (128 × 64, sold as SSD1306 but driven as an SH1106) and TTP223B touch sensor.

## 2. Features and decisions

### Features

| Feature | What it does | Stage |
| --- | --- | --- |
| Animated face | Ten expressions with blinking, moving eyes and smooth changes | 2 |
| Touch | A tap or a hold starts a reaction, even without internet | 2 |
| Heartbeat LED | Beats softly whenever the robot is on | 1 |
| Online heartbeat | A small heart on the screen beats while the other robot is connected | 3 |
| Two clocks | Shows your time and their time | 3 |
| Over-the-air updates | New firmware is fetched and installed over Wi-Fi, no USB cable needed | 3 |
| Drawings | Drawn on the webpage, shown for 5 seconds, then the face returns | 4 |
| Text, emoji and heart messages | Sent from the webpage, shown for 8 seconds | 4 |
| Emotional sync | Each robot reacts to the other but keeps its own mood | 5 |
| Touch glow and buzzer | Touching one robot makes the other glow and play a short tune | 5 |
| Activity | Free, busy, studying, working or sleeping, set on the webpage | 5 |
| Shared pet | Both robots care for one virtual pet | 6 |
| Reminders | Up to eight dates, such as birthdays, shown on the day | 6 |

### Decided by Shiva

- Only people with the pairing link can send to the robots, and messages are encrypted.
- Use economical parts, such as the TP4056 charger instead of the BQ24074.
- The robots should be cute and look like the LoveLink picture.
- Each stage is confirmed on real hardware before the next one begins. Stage 2 was written early so that stages 1 and 2 can be tested together.

* Build one robot first. It must work fully on its own, and sync by itself once a second robot is connected.
* Get the hardware and software working before the outer cover.

### Proposed, not yet confirmed

- Keep the ESP32 DevKit V1 instead of the picture’s ESP32-C3. It runs every feature here.
- Light the chest heart with an ordinary LED behind a heart-shaped window, as the original specification asks for no shaped or custom LED.
- Use a passive buzzer, because an active one can only beep.
- Faces are one colour, because the SSD1306 is monochrome. Tinted film over a white screen could give blue and pink faces.

## 3. System architecture

The robots never connect to each other directly, so they work from any two places with Wi-Fi. No paid server, domain or always-on computer is needed.

*Diagram: Both robots and the webpage talk only through the broker (system architecture · planned from stage 3)*

Robot A, blue · Screen: animated face · Touch: starts a reaction · LED: heartbeat · All three work offline\
EMQX public broker · Passes encrypted messages · Robots use TLS, port 8883 · Free and shared by everyone\
Robot B, pink · Same parts and firmware · Different robot ID · Keeps its own mood · Can be in another city\
Webpage on your phone · Sends drawings and texts · Shows both robots’ moods\
GitHub Pages · Hosts the webpage files · Never receives the key\
Secure WebSocket,\
port 8084\
loads

If the internet drops, each robot keeps its face, touch and heartbeat, and reconnects by itself later. A robot that is switched off misses drawings and messages; the webpage shows them as not confirmed and offers to send again.

### One robot or two

One robot works alone, and the same firmware syncs when a second robot appears. Nothing needs to be uploaded again to the first robot.

| Situation | What the robot does |
| --- | --- |
| No Wi-Fi | Face, touch reactions, own moods and heartbeat |
| Wi-Fi, no second robot | All of the above, plus drawings and messages from the webpage, clock, reminders and its own pet |
| Second robot online | All of the above, plus mood sync, touch glow, their time and the shared pet |
| Second robot goes offline | Returns to working alone, without an error or a frozen face |

The first row, without Wi-Fi, is what the stage 2 code already does. The other rows arrive with stages 3 to 6.

## 4. Hardware

Both robots use the same parts and pins. Buy the stage 1 parts first; the power parts can wait until the prototype works.

### Pins

| Part | ESP32 pin label | GPIO |
| --- | --- | --- |
| OLED SDA | D21 | 21 |
| OLED SCL | D22 | 22 |
| Touch sensor output | D27 | 27 |
| Heartbeat LED, through 220 Ω | D26 | 26 |
| Push button (stage 6) | D25 | 25 |
| Battery sensing (stage 5) | D34 | 34 |

The OLED and touch sensor take power from 3V3 and GND. For stage 1, the LED’s long leg goes to D26 through the resistor and its short leg goes to GND. The buzzer’s pin is not chosen yet.

### Shopping list for two robots

One robot comes first, so the second ESP32, OLED and touch sensor can wait. For the other parts, half of the Buy quantity is enough for one robot.

| Item | Have | Buy | Needed for |
| --- | --- | --- | --- |
| ESP32 DevKit V1 (ESP32-WROOM-32) | 1 | 1 | Stage 1 |
| SSD1306 OLED, 0.96 inch, 128 × 64, 4 pins | 1 | 1 | Stage 1 |
| TTP223 touch sensor | 1 | 1 | Stage 1 |
| 5 mm LED, red for testing |  | 2 | Stage 1 |
| 220 Ω resistor |  | 2 | Stage 1 |
| Breadboard and jumper wires |  | 1 set | Stage 1 |
| Micro-USB data cable |  | 1 | Stage 1 |
| [TP4056 USB-C charger with protection, six pads](https://robu.in/product/tp4056-1a-li-ion-battery-charging-board-micro-usb-with-current-protection-type-c-connector/) |  | 2 | Power |
| [7Semi TPS61023 5 V boost board](https://evelta.com/7semi-tps61023-3-7a-5v-out-mini-boost-converter-breakout/) |  | 2 | Power |
| [NOVA 103450 LiPo, 3.7 V, 2000 mAh, with protection PCB](https://robu.in/product/nova-103450-2000mah-3-7v-lipo-battery-pack/) |  | 2 | Power |
| 1N5817 Schottky diode |  | 6 | Power |
| 470 µF electrolytic capacitor, 10 V or more |  | 2 | Power |
| 100 µF electrolytic capacitor, 10 V or more |  | 2 | Power |
| 100 nF ceramic capacitor |  | 2 | Power |
| 100 kΩ resistor, 1% |  | 6 | Power |
| KCD11 mini rocker switch, 3 A, about 10 × 15 mm |  | 2 | Power |
| Connector pair to match the battery plug |  | 2 | Power |
| 5 V adapter, 2 A or more, with USB-A to USB-C cable |  | 1 or 2 | Power |
| Prototype PCB and 22 AWG wire |  | 2 boards | Power |
| Passive buzzer, push button, transistors |  | Wait | Stages 5 and 6 |
| 3D-printed body, 24 self-tapping M2.5 × 8 mm screws, 4 cable ties |  | Wait | Assembly |

The power stage also needs a multimeter and a soldering iron. Some items marked to buy may already be at home.

## 5. Power system

The robot is designed to run from USB-C while the battery charges, then move to the battery when USB-C is unplugged. The charger, boost board and battery cost about ₹435 per robot at listed prices, against ₹852 with a BQ24074 charger. This circuit has not been built yet.

Two diodes choose the source: D2 brings in USB power, and D3 brings in the battery when USB is gone. The TP4056 only charges the battery. The boost board holds 5 V for the ESP32. The full schematic is in the [power system design](https://claude.ai/artifact/7GeSK9BwUNUmXfPFDRURBt).

### Power wiring

| From | To |
| --- | --- |
| USB-C adapter | Charger USB-C socket |
| Battery + | Charger B+ |
| Battery − | Charger B−, and nothing else |
| Charger IN+ | D2, end without the band |
| Charger OUT+ | D3, end without the band |
| D2 and D3, banded ends | Switch S1, first terminal |
| Switch S1, second terminal | Boost board input |
| Charger OUT− | Boost board GND, which is the robot’s ground |
| C1, 100 µF | Boost input (+) and GND (−) |
| R3, 100 kΩ | Between boost EN and boost input |
| Boost 5 V output | D1, end without the band |
| D1, banded end | ESP32 VIN |
| C2, 470 µF | ESP32 VIN (+) and GND (−) |
| Boost GND | ESP32 GND |
| Charger OUT+ | R1, 100 kΩ, to GPIO 34 |
| GPIO 34 | R2, 100 kΩ, to GND, with C3, 100 nF, across it |

Battery voltage is twice the voltage at GPIO 34, so a full battery reads 2.10 V at the pin.

### Expected performance

| Measure | Estimate |
| --- | --- |
| Runtime, typical (150 mA at 5 V) | 7 hours |
| Runtime, Wi-Fi power saving on | 11 hours |
| Runtime, heavy use | 4.6 hours |
| Charging time at 1 A | 2.5 to 3 hours |

### Low battery

The planned firmware shows a sleepy face at 3.5 V. At 3.3 V for 10 seconds, it turns off Wi-Fi, screen and LED and sleeps. The battery’s own protection board and the charger’s protection chip are the backups.

### Safety rules

1. Connect the battery last, and disconnect it before soldering.
2. Check battery polarity with a meter, because plug polarity is not standard.
3. Never join B− to any other ground. That bypasses the over-discharge protection.
4. Never connect the battery, charger or boost board to the 3V3 pin.
5. Do not use a swollen, dented or hot battery, and stay with the robot while it charges.
6. Switch S1 off before plugging in the Micro-USB programming cable, unless the DevKit has passed the diode test in section 9.

## 6. Firmware

Both robots run the same Arduino C++ firmware, and only `ROBOT_ID` in `config.h` differs (`'A'` or `'B'`). Nothing in the main loop waits, so the face, touch and LED keep running together.

| File | Job | State |
| --- | --- | --- |
| `EmotionSync.ino` | Start-up and main loop | Written |
| `config.h` | Robot ID, pins and timings | Written |
| `display_manager.h` | Starts and reconnects the OLED | Written |
| `face_animation.h` | Expressions, blinking, eye movement, reactions | Written |
| `emotion_types.h` | The ten emotions | Written |
| `input_manager.h` | Short and long touch, without false triggers | Written |
| `led_manager.h` | Heartbeat pattern | Written |
| `wifi_manager.h` | Wi-Fi connection and recovery | Stage 3 |
| `mqtt_manager.h` | Secure connection to the broker | Stage 3 |
| `message_protocol.h` | Builds, encrypts and checks messages | Stage 3 |
| `ota_manager.h` | Checks, downloads and installs new firmware | Stage 3 |
| `drawing_manager.h` | Checks pictures and times their display | Stage 4 |
| `emotion_manager.h` | Own mood, other robot’s mood, reactions | Stage 5 |
| `power_monitor.h` | Battery voltage and low-battery sleep | Stage 5 |

Network work will run in its own task, because a secure connection takes long enough to freeze the face.

### Faces and touch

The ten expressions are neutral, happy, sad, angry, surprised, excited, sleepy, curious, worried and love. The face blinks every 2 to 6 seconds and sometimes changes expression by itself.

- **Tap:** surprised, then happy for 3 seconds, then the earlier face.
- **Hold for 1 second:** heart eyes for 4 seconds, happy for 1.5 seconds, then the earlier face.

### How one robot reacts to the other

| Other robot is | This robot shows |
| --- | --- |
| Happy | Happy or excited |
| Sad | Worried, comforting |
| Angry | Concerned |
| Surprised | Curious |
| Sleepy | Sleepy |
| Love | Affectionate |
| Neutral | Neutral |

A reaction is temporary and is never sent on as a new emotion, which prevents the two robots from triggering each other endlessly.

### Over-the-air updates

Once Wi-Fi exists in stage 3, new firmware can be installed without a USB cable. No paid service is used: the binary is hosted as a public file, the same free hosting already planned for the webpage.

- **Trigger:** only a `command` message with the pairing key can start one, the same channel and encryption already used for the pet and activity. The webpage gets an "Update" button for this.
- **Source:** the command carries a version number, a download URL and a SHA-256 checksum, pointing at a `.bin` built from this repository.
- **Safety:** the robot downloads to the inactive flash partition, checks the SHA-256 before doing anything else, and only switches partitions after that check passes. The ESP32's own rollback feature reverts to the previous firmware if the new one fails to start cleanly, so a bad update cannot brick the robot.
- **While it downloads:** the face, touch and heartbeat keep running, because the download runs in its own task, same as the other network work. The robot briefly pauses everything only for the few seconds it takes to write the verified image and reboot.
- **Never on a reaction:** an update never starts by itself from a mood or a touch; it only starts from an explicit command, same rule as not sending a reaction on as a new emotion.
- **Hosting:** the repo is public (decided 2026-12-29), so the manifest and `.bin` are served straight from this repo, such as GitHub Pages, with no second repo needed.

### Arduino setup

1. Install [Arduino IDE 2](https://www.arduino.cc/en/software).
2. In **File > Preferences**, add this board manager URL: `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
3. In **Boards Manager**, install **esp32 by Espressif Systems**, version 3.x or 4.x.
4. In **Manage Libraries**, install **Adafruit SH110X** and choose **Install all**. This adds Adafruit GFX and BusIO. (Our OLED is an SH1106 clone sold as "SSD1306"; the SSD1306 library gives an unclear picture on it.)
5. Open `EmotionSync.ino`, keeping its folder name as `EmotionSync`.
6. Choose **ESP32 Dev Module**, set **Tools > Partition Scheme > Minimal SPIFFS (min_spiffs)** (1.9MB per OTA app slot; needed from stage 3 on for BLE+Wi-Fi+TLS), and your port, then **Upload**. If it waits at `Connecting....`, hold the **BOOT** button.
7. Open the **Serial Monitor** at **115200 baud** and press **EN** once.

## 7. Messages, pairing and webpage

Only people with the pairing link can send, and everything they send is encrypted. None of this section is coded yet.

### Pairing

The link holds a secret key shared by both robots and your phones. Messages are encrypted with AES-GCM, and robots ignore anything made without the key. Browsers do not send the key to the website’s server. Anyone who receives the link can send, so share it with care.

### Message topics

Each topic starts with a random project name, then `botA` or `botB`. All use MQTT QoS 1.

| Topic | Sent by | Carries |
| --- | --- | --- |
| `status` | Robot | Online or offline, battery, time zone, firmware version |
| `mood` | Robot | Emotion and activity |
| `pet` | Robot | Its care counts for the shared pet |
| `event` | Robot | Touches |
| `ack` | Robot | Whether a message was shown, rejected or too old |
| `drawing` | Webpage | 128 × 64 picture, shown for 5 seconds |
| `message` | Webpage | Text or emoji turned into a 128 × 64 picture, shown for 8 seconds |
| `command` | Webpage | Set activity, feed or play with the pet |
| `settings` | Webpage | Reminder dates, time zone, mute |

The broker keeps the latest `status`, `mood` and `pet`, so a robot that reconnects catches up at once.

### Message format

| JSON field | Meaning |
| --- | --- |
| `v` | Protocol version, starting at 1 |
| `id` | Unique message ID, used to drop duplicates |
| `from`, `to` | Sender and recipient. A robot rejects anything not addressed to it |
| `session`, `seq` | ID made at each start, plus a counter. Repeated or older counts are rejected |
| `ts` | Time sent, so old drawings and messages expire |
| `type` | Same word as the topic |
| `data` | The content |

Everything except `v` is encrypted. A picture must be exactly 1,024 bytes once decoded, and robots reject messages larger than 3,072 bytes.

### Webpage

It will work on phones and computers and is hosted free on GitHub Pages.

- **Draw:** 128 × 64 canvas with brush, eraser, brush size, clear, symbols and preview.
- **Send:** choose Robot A or B. It says “sent” when the broker accepts a message, and “shown” only after the robot confirms.
- **See:** both moods, connection status and time of the last update.

### Limits

- The free broker is offered for [learning, testing and prototyping](https://www.emqx.com/en/mqtt), with no uptime guarantee.
- Encryption hides what is sent, not that something was sent.

## 8. Robot body

The 3D-printable body is designed but has not been printed. One robot is white and blue, and the other is pink with a bow. Both have antennas, round ears, a black visor and a glowing heart. **Do not print the head until the parts below are measured.**

It is 101 mm tall, 90 mm wide and 66 mm deep. The picture’s robot is about 85 × 75 × 70 mm, but our ESP32 board and battery need more room.

*Image: Computer preview of the blue and pink robots*

### Where things are

- **Touch sensor:** under the top of the head, so you pat it.
- **Heart:** a translucent window lit by the ordinary 5 mm LED.
- **USB-C charging:** at the back.
- **Programming port:** behind the robot’s left ear, which pulls off.
- **Push button:** optional, in the robot’s right ear.
- **Power switch:** underneath.
- **Antennas:** not lit, but hollow, so small LEDs can be added later.

### Measure before printing

| Part | Size the design allows | Basis |
| --- | --- | --- |
| ESP32 DevKit V1 | 51.5 × 28.4 mm | Published, clones vary |
| OLED board | 27.3 × 27.8 mm | Published for a common module |
| TTP223B board | Up to 24 × 24 mm | Common sizes |
| Battery with protection board | 35 × 53 × 11 mm | Estimate |
| TP4056 charger | 17.6 × 28.5 mm | Estimate |
| 5 V boost board | 20 × 26 × 7 mm | Estimate |
| Power switch, KCD11 mini rocker | 8.8 × 13.6 mm cut-out | Estimate |

### Printing

Print `visor`, `chassis` and `base` first to check the fit. One robot needs about 135 g of PLA and 12 hours, using 0.2 mm layers, 3 walls and 15% infill. PETG is safer for `chassis`, because the charger gets warm. The full settings, colours and assembly steps are in `PRINT_AND_ASSEMBLY.md`, inside the body zip.

Blue and pink LEDs are dim on a 3.3 V pin, so the finished robot will drive them from 5 V through a transistor. That circuit is still to be designed.

## 9. Build stages and tests

| Stage | Adds | Done when | Status |
| --- | --- | --- | --- |
| 1. Prototype | ESP32, OLED, touch, LED on USB power | Seven tests pass | Ready to test |
| 2. Face | Ten expressions and touch reactions | Eight tests pass | Ready to test |
| 3. Internet link | Wi-Fi, secure messages, online heart, clocks | Robots reconnect by themselves after an outage | Designed |
| 4. Webpage | Drawings and messages | A drawing shows for 5 seconds, then the face returns | Designed |
| 5. Sync and power | Emotional sync, buzzer, battery, both robots | Both robots react to each other on battery, and unplugging USB-C never restarts them | Designed |
| 6. Together | Shared pet and reminders | Both robots show the same pet, and a reminder appears on its day | Designed |

### Stage 1 tests

Wire with USB unplugged, following the pin table in section 4. Check the OLED’s printed VCC and GND labels first, because some boards swap them and reversed power can destroy the display. Connect nothing to VIN.

| Test | What to do | Expected result |
| --- | --- | --- |
| 1. Start-up | Press EN and read the Serial Monitor | A `[BOOT]` line that names robot A |
| 2. OLED link | Read the next lines | `Device found at 0x3C` or `0x3D`, then `[OLED] Ready` |
| 3. Picture | Look at the display | A frame on all four edges and a sliding block |
| 4. LED | Watch for 10 seconds | A soft double beat |
| 5. Short touch | Tap 5 times | Short rises by exactly 5 |
| 6. Long touch | Hold for 2 seconds | Long rises by exactly 1 |
| 7. Nothing blocks | Hold the pad and watch | The LED and block keep moving |

Wiring drawing and troubleshooting: [stage 1 guide](https://claude.ai/artifact/PDmZSN1GCA3LyfptccAiGG).

### Stage 2 tests

The wiring stays the same. Type commands in the Serial Monitor and press Enter.

| Test | What to do | Expected result |
| --- | --- | --- |
| 1. Idle face | Watch for 30 seconds | Blinks every 2 to 6 seconds and looks around |
| 2. Expressions | Type `t` | Ten different faces |
| 3. Transitions | Watch the tour | Faces slide into each other without flicker |
| 4. Short touch | Tap | Surprised, happy, then the earlier face |
| 5. Long touch | Hold for 1 second | Heart eyes, happy, then the earlier face |
| 6. Lasting face | Type `2`, then tap | Returns to sad after the reaction |
| 7. Spontaneous | Type `0` and wait up to 45 seconds | A brief expression, then neutral |
| 8. Heartbeat | Watch the LED during a tour | The beat never pauses |

Troubleshooting: [stage 2 guide](https://claude.ai/artifact/NkKqU2Sg4R9viu2swdmU3N).

### Power tests

Do these in order with a multimeter, on one robot. Stop at the first wrong reading.

| Test | How | Expected result |
| --- | --- | --- |
| 1. Charger board | Nothing connected. Check continuity and the charge resistor | IN− to OUT− beeps and IN− to B− does not. Resistor is marked 122 |
| 2. Charging | Connect the battery, then USB-C | Charging light on, and 4.75 to 5.25 V across IN+ and IN− |
| 3. DevKit diode | Disconnect D1, power the DevKit from Micro-USB, measure VIN | About 4.7 V means the diode is fitted. About 5.0 V means it is missing |
| 4. Power path | Fit D2, D3, S1 and the boost board, with D1 still disconnected | 4.9 to 5.3 V from the boost board on USB and on battery |
| 5. Robot load | Unplug USB-C and switch S1 off. Connect D1 and the ESP32 with a meter in series with battery +, then switch on | VIN 4.5 to 5.0 V, about 150 to 370 mA from the battery |
| 6. Unplugging | Remove the meter. With Wi-Fi running and the PC disconnected, unplug and replug USB-C 20 times | The robot never restarts |
| 7. Battery sensing | Compare twice the GPIO 34 voltage with the meter across OUT+ and OUT− | Within 0.1 V |
| 8. Charging while running | Start with a part-used battery and leave USB-C in | The light shows full, and the battery stays below 4.25 V and never feels hot |

## 10. Open items and files

### Needed from Shiva

- [x] Run the stage 1 tests, then the stage 2 tests, and share which ones passed. Both passed on real hardware on 2026-12-29.
- [ ] Ask the battery seller for the maximum charge current (1 A or more is needed), cut-off voltage and connector.
- [x] [Connect GitHub](https://claude.ai/connect-github) so the Emosync repo can be created. Done; jenybhatt is a confirmed collaborator.
- [x] Choose a private or public repo. Made public on 2026-12-29, so GitHub Pages and OTA files can live in this repo.

### Still to design

- [ ] Final body sizes, once the real parts are measured
- [ ] Transistor circuit for the blue and pink heart LEDs
- [ ] Buzzer pin and circuit

### Where the files are

The stage 1 and 2 code, guides and power design are in `C:\Users\adity\OneDrive\Desktop\Interesting Stuff\Emosync`.

| Folder | Contents |
| --- | --- |
| `firmware\stage1\EmotionSync` | Hardware test code |
| `firmware\stage2\EmotionSync` | Animated face code |
| `firmware\tests` | Tests that run on a PC |
| `docs` | Guides and power design |
| enclosure | Robot body print files, pictures and assembly steps |

### Detailed documents

- [Stage 1 guide](https://claude.ai/artifact/PDmZSN1GCA3LyfptccAiGG)
- [Stage 2 guide](https://claude.ai/artifact/NkKqU2Sg4R9viu2swdmU3N)
- [Power system design](https://claude.ai/artifact/7GeSK9BwUNUmXfPFDRURBt), with calculations and datasheet sources
- [Feature plan and message protocol](https://claude.ai/artifact/Kg6VELU12N9wFQX86rmdB7)
