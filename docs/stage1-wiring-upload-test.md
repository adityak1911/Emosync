# EmotionSync stage 1: wiring, upload and test

Dec 29, 2026

Stage 1 proves that the ESP32, OLED, touch sensor and LED work together on one breadboard, powered only by the DevKit’s own USB port. Build one robot first, then repeat the same steps for the second.

## Wiring

Wire everything with the USB cable unplugged. Match the names printed on your own boards, because the order of the pins differs between sellers.

*Diagram: Every part runs from the DevKit 3V3 pin; nothing connects to VIN (stage 1 wiring · 9 connections)*

ESP32 DevKit V1 · 3V3 · GND · D21 · D22 · 3V3 · GND · D27 · D26 · GND\
SSD1306 OLED · VCC · GND · SDA · SCL\
TTP223 touch · VCC · GND · I/O (or SIG, OUT)\
220 ohm\
5 mm LED · Long leg (+) · Short leg (−)\
3V3 and GND are drawn more than once: use the breadboard rails to share those pins.

| From | To ESP32 pin label | GPIO |
| --- | --- | --- |
| OLED VCC | 3V3 |  |
| OLED GND | GND |  |
| OLED SDA | D21 | 21 |
| OLED SCL (or SCK) | D22 | 22 |
| TTP223 VCC | 3V3 |  |
| TTP223 GND | GND |  |
| TTP223 I/O (or SIG, OUT) | D27 | 27 |
| LED long leg, through a 220 Ω resistor | D26 | 26 |
| LED short leg | GND |  |

Leave D25 (optional button) and D34 (battery sensing) unconnected; the stage 1 code does not use them. None of the pins in use is a [boot-strapping pin](https://lastminuteengineers.com/esp32-pinout-reference/) (0, 2, 5, 12, 15).

**Check before you plug in USB:**

- [ ] OLED VCC and GND go to the matching labels. Some OLED boards have these two swapped, and reversed power can destroy the display.
- [ ] Nothing is connected to VIN, and no battery or charger is attached.
- [ ] 3V3 and GND are not touching. With a multimeter on continuity, the two rails must not beep.
- [ ] The 220 Ω resistor is in series with the LED. At 3.3 V, a red LED then draws about 6 mA.

## Arduino IDE setup

You need the ESP32 board package and three Adafruit libraries, all free.

1. Install Arduino IDE 2 from [arduino.cc](https://www.arduino.cc/en/software).
2. Open **File > Preferences** and paste this into **Additional boards manager URLs**: `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
3. Open **Tools > Board > Boards Manager**, search for `esp32`, and install **esp32 by Espressif Systems**. Use version 3.x or 4.x; the code stops with a clear message on 2.x.
4. Open **Sketch > Include Library > Manage Libraries** and install **Adafruit SSD1306**. Choose **Install all** when it offers the other libraries.

| Library | What it does | Version compiled |
| --- | --- | --- |
| Adafruit SSD1306 | Sends the picture to the OLED | 2.5.18 |
| Adafruit GFX Library | Draws text and shapes | 1.2.3 |
| Adafruit BusIO | I2C support used by the other two | 1.17.4 |

## Upload

1. Unzip `EmotionSync_stage1.zip`. Keep the folder name `EmotionSync`, because the Arduino IDE requires it to match `EmotionSync.ino`.
2. Open `EmotionSync.ino`. The other files open as tabs.
3. In `config.h`, keep `ROBOT_ID = 'A'` for the first robot and use `'B'` for the second.
4. Connect the DevKit with a Micro-USB cable that carries data, not only power.
5. Choose **Tools > Board > esp32 > DOIT ESP32 DEVKIT V1**, then choose the new port under **Tools > Port**.
6. Click **Upload**. If it waits at `Connecting....`, hold the **BOOT** button until writing starts.
7. Open **Tools > Serial Monitor** at **115200 baud** and press **EN** once to restart the board. Keep your finger off the touch pad while it starts.

## Tests and expected results

Stage 1 passes when all seven tests give the expected result on your hardware.

| Test | What to do | Expected result |
| --- | --- | --- |
| 1. Start-up | Press EN and read the Serial Monitor | A `[BOOT]` line that names robot A |
| 2. OLED link | Read the next lines | `[I2C] Device found at 0x3C` (or `0x3D`), then `[OLED] Ready` |
| 3. OLED picture | Look at the display | A frame on all four edges, “EmotionSync Bot A”, and a block sliding left and right |
| 4. LED | Watch for 10 seconds | A soft double beat every 1.4 s that never goes fully dark |
| 5. Short touch | Tap the pad 5 times | The circle fills on each tap and Short rises by exactly 5 |
| 6. Long touch | Hold the pad for 2 seconds | Long rises by exactly 1 and Short does not change |
| 7. Nothing blocks | Hold the pad while you watch | The LED keeps beating and the block keeps moving |

The Serial Monitor also prints a `[STATUS]` line every 5 seconds. The longest loop should be a few tens of milliseconds.

## Troubleshooting

Unplug USB before you change any wire.

| What you see | Likely cause | What to do |
| --- | --- | --- |
| No port in the IDE | Charge-only cable or missing USB driver | Try another cable. Then read the USB chip’s marking (often CP2102 or CH340) and install its driver |
| `No device found` | OLED wiring | Check VCC and GND first, then swap SDA and SCL if they are crossed |
| Address found, but the picture is shifted or has random dots at an edge | The display may be an SH1106, common on 1.3 inch boards | Tell me. It [needs a different library](https://www.universal-solder.ca/troubleshooting-oled-random-pixel/) |
| Touch stays at “no”, status says `WAITING` | The output is HIGH when nobody touches it | Take your finger off and press EN. If it stays, set `TOUCH_ACTIVE_HIGH = false` in `config.h` |
| One tap turns touch on and the next turns it off | The module is set to toggle mode | Open its TOG solder jumper (often marked B) |
| Touches appear by themselves | Loose GND or a long OUT wire | Shorten the wires and keep them away from the pad |
| LED is dark | LED is reversed | Turn it around. The long leg faces the resistor |
| LED is very dim | Blue and white LEDs have little headroom at 3.3 V | Use a red, yellow or standard green LED |
| Upload fails with an `ESP_ARDUINO_VERSION` or “Please update” error | Old board package | Update **esp32 by Espressif Systems** to 3.x or newer |

## Code and sources

The firmware compiles for the DOIT ESP32 DEVKIT V1 on board package 3.3.13 and 4.0.0. Its touch, LED and display logic also passed tests on a PC. It has not run on a real ESP32, which is what the tests above are for.

| File | Contents |
| --- | --- |
| `EmotionSync.ino` | Start-up and main loop |
| `config.h` | Robot identity, pins and timings |
| `display_manager.h` | OLED start-up, reconnection and test screen |
| `input_manager.h` | Touch debouncing, short and long touch |
| `led_manager.h` | Heartbeat pattern |

**Sources**

- [TTP223B datasheet](https://binarytech-dz.com/wp-content/uploads/2022/03/TTP223B-Touch-Switch-Datasheet.pdf): 2.0 to 5.5 V supply, HIGH on touch by default, about 0.5 s to settle after power-on
- [ESP32 pin reference](https://lastminuteengineers.com/esp32-pinout-reference/): strapping pins, input-only pins, default I2C pins
- [SSD1306 module guide](https://esp32.co.uk/ssd1306-oled-display-pinout-i2c-spi-address-esp32/): 3.3 V wiring, I2C addresses, varying pin order
- [Espressif PWM reference](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/ledc.html) and [installation guide](https://docs.espressif.com/projects/arduino-esp32/en/latest/installing.html)
