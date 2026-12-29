# EmotionSync power system design

Dec 29, 2026

Each robot uses a ₹19 TP4056 USB-C charger module, two diodes that pick USB or battery power, a 2000 mAh LiPo cell and a 5 V boost board. The three main parts cost about ₹435 per robot, against ₹852 with a BQ24074 charger. It should run about 7 hours on battery and recharge in roughly 3 hours while operating.

This is a design checked against published documents, not yet against hardware. Three facts are not published by the sellers, so check them:

- **Before buying the cell:** ask the seller for its maximum charge current (1 A or more is needed), its cut-off voltage and its connector.
- **When the charger arrives:** confirm its ground pads and charge resistor with Test 1.
- **When the boost board arrives:** the shop pages do not give its pin order. Wire it by the printed labels, never by position.

## Power schematic

The schematic is the same for Robot A and Robot B.

*Diagram: Two diodes choose USB power first, then the battery (power schematic for one robot, positive wires only)*

IN+, 5 V\
OUT+\
USB-C adapter · 5 V, 2 A or more\
TP4056 charger module · USB-C in, charges at 1.0 A · IN+ carries the USB 5 V · OUT+ carries the battery\
D2 and D3, 1N5817 · D2 from IN+ · D3 from OUT+ · Bands joined, towards S1\
S1 power switch · 3 A or more · Charging works when off\
LiPo cell, 2000 mAh · 3.7 V, 4.2 V when full · Wired to B+ and B- only\
Battery sensing · OUT+, R1 100k, R2 100k · C3 100 nF across R2\
TPS61023 boost board · Holds 5 V on USB or battery · C1 100 uF in, R3 100k to EN\
D1 1N5817 · Band faces the ESP32 · Blocks PC USB from · feeding the boost\
ESP32 DevKit V1 · VIN takes 5 V, C2 470 uF · GPIO 34 takes the sense line · 3V3 feeds OLED and touch\
PC, for programming · Micro-USB on the DevKit\
OUT- is the shared ground. Keep B- separate from it. · Only the positive wires are drawn above.

The TP4056 only charges the cell. D2 and D3 are the power path: whichever side has the higher voltage feeds the robot.

- **USB-C connected:** D2 supplies about 4.7 V. D3 blocks, so the robot takes nothing from the cell and charging can finish properly.
- **USB-C unplugged:** D3 starts conducting by itself, with nothing to switch. The boost board holds 5 V, so the ESP32 should not reset. Test 6 confirms this on the real hardware.

## Parts to order

Quantities are for one robot; double them for the pair. Prices are the listed ones, and stock can change.

| Part | Exact choice | Why this one | Listed price |
| --- | --- | --- | --- |
| Charger | [TP4056 USB-C module with protection](https://robu.in/product/tp4056-1a-li-ion-battery-charging-board-micro-usb-with-current-protection-type-c-connector/), six pads | Charges at 1 A and protects the cell | ₹19 |
| 5 V regulator | [7Semi TPS61023 boost board](https://evelta.com/7semi-tps61023-3-7a-5v-out-mini-boost-converter-breakout/) | Holds 5 V across the whole battery range | ₹87 |
| Battery | [NOVA 103450, 2000 mAh, with protection PCB](https://robu.in/product/nova-103450-2000mah-3-7v-lipo-battery-pack/) | Single 3.7 V cell with its own protection | ₹329 |
| D1, D2, D3 | 1N5817 Schottky diode, three pieces | D2 and D3 pick the power source, D1 blocks PC power |  |
| S1 | Slide or rocker switch, 3 A or more | Turns the robot off while still allowing charging |  |
| R1, R2 | 100 kΩ, 1%, two pieces | Battery voltage divider |  |
| R3 | 100 kΩ | Keeps the boost board enabled |  |
| C1 | 100 µF, 10 V or more, electrolytic | Steadies the boost input |  |
| C2 | 470 µF, 10 V or more, electrolytic | Covers Wi-Fi current bursts |  |
| C3 | 100 nF ceramic | Steadies the battery reading |  |
| Adapter | 5 V USB adapter, 2 A or more, with a USB-A to USB-C cable | Any phone charger of this rating works |  |

Buy the six-pad charger with B+, B−, OUT+ and OUT−. The four-pad version has no protection. A 1N5819 can replace the 1N5817, with slightly more voltage lost.

**Costlier option:** the [SmartElex BQ24074 board](https://robu.in/product/smartelex-solar-lithium-ion-poly-charger-bq24074/) at ₹436 replaces the TP4056, D2 and D3. It has the power path built in and lowers the charging current when the adapter is overloaded. It would add ₹417 per robot and needs its own wiring table.

### Shopping list for two robots

This covers everything for both robots. Subtract what you already have. The last column compares it with the emailed components list.

| Item | Quantity | Compared with the emailed list |
| --- | --- | --- |
| ESP32 DevKit V1 (ESP32-WROOM-32) | 2 | Same |
| SSD1306 OLED, 0.96 inch, 128 × 64, I2C with 4 pins | 2 | Same |
| TTP223 touch sensor | 2 | Same |
| 5 mm LED | 2 | Same |
| TP4056 USB-C charger with protection, six pads | 2 | Same |
| 7Semi TPS61023 5 V boost board | 2 | Replaces the MT3608 |
| 3.7 V 2000 mAh LiPo with protection PCB | 2 | Same, but protection is required |
| 1N5817 Schottky diode | 6 | **Added** |
| 470 µF electrolytic capacitor, 10 V or more | 2 | **Added** |
| 100 µF electrolytic capacitor, 10 V or more | 2 | Same |
| 100 nF ceramic capacitor | 2 | 4 listed, spares are fine |
| 100 kΩ resistor, 1% | 6 | Up from 4 |
| 220 Ω resistor | 2 | Same |
| On/off switch, 3 A or more | 2 | Check the rating of a miniature one |
| Connector pair matching the battery plug | 2 | Same, buy after choosing the battery |
| 5 V USB adapter, 2 A or more, with USB-A to USB-C cable | 1 or 2 | **Added**, a phone charger will do |
| Micro-USB data cable | 1 | **Added**, for programming |
| Breadboard and jumper wires | 1 set | For the first prototype |
| Prototype PCB and 22 AWG wire | 2 boards | Solder the power circuit, as breadboard contacts are unreliable at 1 A |
| Enclosure, screws and spacers | 2 sets | Buy last, once the parts are assembled and measured |

The 10 kΩ resistors, 47 kΩ resistors and 10 µF capacitors on the emailed list are not used in this design. You also need a multimeter and a soldering iron.

The emailed list says to turn the robot off while charging. That applies to a TP4056 wired without D2 and D3. With those diodes fitted, the robot is designed to stay on while it charges.

## Wiring tables

Follow the labels printed on each board. The charger’s pads are IN+, IN−, B+, B−, OUT+ and OUT−. If your board’s labels differ, stop and send a photo.

### Main power path

| From | To | Note |
| --- | --- | --- |
| USB-C adapter | Charger USB-C socket | The only charging input |
| Battery + | Charger B+ | Check polarity with a meter first |
| Battery − | Charger B− | Connect nothing else to B− |
| Charger IN+ | D2, end without the band | This pad carries the USB 5 V |
| Charger OUT+ | D3, end without the band |  |
| D2 and D3, banded ends | S1, first terminal | Join both bands here |
| S1, second terminal | Boost input (VIN or IN) | Use 22 AWG wire or thicker |
| Charger OUT− | Boost GND | This is the robot’s ground |
| C1 + and − | Boost input and GND | Mount close to the boost board |
| R3 | Between boost EN and boost input | Keeps it on, whatever the board’s default |
| Boost 5 V output | D1, end without the band |  |
| D1, banded end | ESP32 VIN |  |
| C2 + and − | ESP32 VIN and GND | Mount close to the ESP32 |
| Boost GND | ESP32 GND |  |

Never join B− to any other ground. That would bypass the over-discharge protection.

### Battery sensing on GPIO 34

| From | To |
| --- | --- |
| Charger OUT+ | R1, first end |
| R1, second end | GPIO 34 (marked D34) |
| GPIO 34 | R2, first end |
| R2, second end | GND |
| C3 | Between GPIO 34 and GND |

Battery voltage = GPIO 34 voltage × 2. A full cell gives 2.10 V, inside the ESP32’s 150 to 2450 mV range at its highest attenuation setting. The divider draws 21 µA from a full cell.

### Loads

| Load | Supply |
| --- | --- |
| OLED VCC, TTP223 VCC | ESP32 3V3 |
| LED | GPIO 26 through 220 Ω |

Never connect the charger, battery or boost board to the 3V3 pin.

## Charging, consumption and runtime

### Charging current

The module charges at 1.0 A, which is 0.5C for a 2000 mAh cell. A resistor on the module sets this, normally 1.2 kΩ and marked 122.

- **Time:** about 2.5 to 3 hours from empty, including the slow finish. This is an estimate.
- **Input current:** about 1.2 A, made up of 1.0 A for the cell and 0.2 A for the robot. Short Wi-Fi bursts add more. The module does not reduce charging when the adapter is overloaded, so use a 2 A adapter, not a PC port.
- **Heat:** about 1.3 W in the charger chip at a 3.7 V cell. Leave air space and vents around it, and keep it away from the cell.

If the cell’s maximum charge current is below 1 A, replace the 122 resistor with 2 kΩ. That gives about 580 mA and a charge time of roughly 4 to 5 hours.

### Current consumption

The ESP32 figure is an estimate built on Espressif’s datasheet: 95 to 100 mA receiving and up to 240 mA transmitting. Test 5 replaces these estimates with a measurement.

| Load | Typical | Basis |
| --- | --- | --- |
| ESP32, Wi-Fi on, no power saving | 110 mA | Datasheet receive current plus transmit bursts |
| OLED | 18 mA | Estimate, varies with lit pixels |
| Heartbeat LED | 2 mA | Estimate, 6 mA peak through 220 Ω |
| DevKit regulator, USB chip, power light, touch sensor | 20 mA | Estimate, regulator alone is 5 mA |
| **Total at 5 V** | **150 mA** |  |

Peak design load is 550 mA at 5 V, which is a brief 1.3 A or so from a nearly empty cell.

### Runtime

Runtime = 2000 mAh × 0.85 usable ÷ battery current. Battery current allows for a boost board that is 85 to 88% efficient and 0.3 V lost in D3.

| Case | Load at 5 V | Battery current | Runtime |
| --- | --- | --- | --- |
| Wi-Fi power saving on | 90 mA | 150 mA | 11 hours |
| Typical | 150 mA | 250 mA | 7 hours |
| Heavy use | 220 mA | 368 mA | 4.6 hours |

## Battery protection and safe wiring

Four layers protect the cell from over-discharge.

| Layer | Acts at | What it does |
| --- | --- | --- |
| Firmware warning | 3.5 V | Shows a sleepy or low-battery face |
| Firmware shutdown | 3.3 V for 10 seconds | Turns off Wi-Fi, OLED and LED, then deep sleeps |
| Cell’s own protection PCB | Seller to confirm | Disconnects the cell |
| Charger module’s DW01A chip | About 2.4 V | Disconnects the robot from the cell |

The module also cuts off above about 4.28 V and at roughly 3 A.

In deep sleep the DevKit’s own regulator and USB chip still draw current, so switch the robot off or charge it soon after a shutdown. The firmware should wake every 5 minutes and restart only above 3.6 V.

### Programming with a PC

D1 stops the PC’s 5 V reaching the boost board. The DevKit’s own diode stops the boost board feeding the PC, but some clone boards may leave that diode out. Run Test 3 before connecting both. If it fails, always switch S1 off before plugging in the Micro-USB cable.

### Rules while building

1. Connect the battery last, and disconnect it before any soldering.
2. Check battery plug polarity with a meter before soldering it to B+ and B−. Plug polarity is not standard, and a reversed cell can destroy the board.
3. Never solder to the cell, puncture it, bend it or short its wires.
4. Do not use a swollen, dented or hot cell.
5. Stay with the robot while it charges, on a non-flammable surface.
6. Hold the cell with foam tape, away from screws and the charger board.

## Bring-up tests

Do these in order on one robot, using a multimeter. Stop at the first reading that is out of range.

| Test | How | Expected result |
| --- | --- | --- |
| 1. Charger module | Nothing connected. Check continuity between pads and read the charge resistor | IN− to OUT− beeps, IN− to B− does not. Resistor marked 122. If not, stop and send a photo |
| 2. Charger with battery | Connect the battery, then USB-C | Charging light on. IN+ to IN− at 4.75 to 5.25 V |
| 3. DevKit diode | Disconnect D1. Power the bare DevKit from Micro-USB and measure VIN | About 4.7 V means the diode is fitted. About 5.0 V means it is missing |
| 4. Power path and boost | Fit D2, D3, S1 and the boost board, with D1 still disconnected | Boost input about 0.2 V below IN+ on USB-C, and about 0.2 V below OUT+ on battery. Boost output 4.9 to 5.3 V in both cases |
| 5. Robot load | Unplug USB-C and switch S1 off. Connect D1 and the ESP32 with a meter in series with battery +, then switch on | VIN at 4.5 to 5.0 V, about 150 to 370 mA from the battery |
| 6. USB transition | Remove the meter. With Wi-Fi running, unplug and replug USB-C 20 times | Uptime keeps counting and the face never restarts |
| 7. Battery sensing | Compare 2 × GPIO 34 voltage with the meter across OUT+ and OUT− | Within 0.1 V, or correct with a calibration factor |
| 8. Charging while running | Start with a part-used battery and leave USB-C in | The light changes to show full. Cell stays below 4.25 V and never feels hot |

If the protection has cut off, OUT+ to OUT− reads near 0 V. Connect USB-C briefly to reset it.

For Test 6, keep the PC’s Micro-USB disconnected, because PC power would hide a fault. The firmware needs to show its uptime and last reset reason on the OLED.

## Sources

- [TP4056 module guide, SolderHub](https://solderhub.com/en/power/tp4056): pads, shared grounds and charge resistor
- [TP4056 notes, Best Microcontroller Projects](https://www.best-microcontroller-projects.com/tp4056.html): charge current table, and why a load must not share the cell while charging
- [TP4056 module listing, Robocraze](https://robocraze.com/products/tp4056-battery-charger-c-type-module-with-protection-1): pad names, 1 A charging, DW01A protection
- [DW01A datasheet](https://uelectronics.com/wp-content/uploads/2021/05/Datasheet-DW01A.pdf): protection voltages
- [TI TPS61023 datasheet](https://www.ti.com/lit/gpn/TPS61023): input range, enable levels, shutdown disconnect
- [Espressif ESP32 datasheet](https://documentation.espressif.com/esp32_datasheet_en.pdf): current, supply and ADC range
- [ESP32 DevKit V1 schematic notes](https://deepbluembedded.com/esp32-pinout-devkit-v1-datasheet-schematic/): VIN diode, regulator and GPIO 34
- [AMS1117 datasheet](https://files.waveshare.com/upload/b/b8/AMS1117-datasheet.pdf): dropout and quiescent current
- [1N5817 datasheet](https://ece-classes.usc.edu/ee459/library/datasheets/1N5817.pdf): forward voltage and band marking
- [TI BQ24074 datasheet](https://www.ti.com/lit/ds/symlink/bq24074.pdf): the costlier option
