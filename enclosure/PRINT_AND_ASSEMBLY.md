# EmotionSync robot body: printing and assembly

Size of one robot: 101 mm tall with antennas (80 mm without), 90 mm across the ears, 66 mm deep. Your reference picture says about 85 x 75 x 70 mm. This one is larger because the ESP32 DevKit V1 and the 2000 mAh battery are larger than the parts in the picture.

**Status:** designed on a computer, not printed yet. Stand-in blocks for the electronics fit with no collisions, and the chassis slides in from below. Several real parts are not measured yet, so do the checks below first.

## Measure before printing

| Part | The design allows | Where the size came from |
| --- | --- | --- |
| ESP32 DevKit V1 | 51.5 x 28.4 mm | Published size, clones vary |
| OLED board | 27.3 x 27.8 mm, lit area 21.7 x 10.9 mm | Published size of a common 0.96 inch module |
| TTP223B board | up to 24 x 24 mm | Common module sizes, measure yours |
| Battery with protection board | 35 x 53 x 11 mm | Estimated from the name 103450, seller gives no size |
| TP4056 USB-C board | 17.6 x 28.5 mm | Estimate |
| 5 V boost board | about 20 x 26 x 7 mm | Estimate, seller gives no size |
| Power switch | 8.8 x 13.6 mm cut-out, KCD11 mini rocker | Estimate for a 10 x 15 mm switch rated 3 A |

If a part differs, change the numbers under `MEASURE THESE` at the top of `emosync_body.py` and run it again (`pip install manifold3d numpy trimesh`, then `python emosync_body.py stl`). `python fit_check.py` lists any collisions; no lines under its two headings means everything fits.

## Print settings

PLA, 0.4 mm nozzle, 0.2 mm layers, 3 walls, 15% infill, 3 mm brim. The files are already turned the right way up. One robot needs about 135 g of filament and 12 hours, as estimated by PrusaSlicer.

| File | Quantity per robot | Blue robot | Pink robot | Supports |
| --- | --- | --- | --- | --- |
| `head.stl` | 1 | White | Light pink | Yes |
| `body.stl` | 1 | White | Light pink | No |
| `base.stl` | 1 | White | Light pink | No |
| `chassis.stl` | 1 | Any | Any | Yes |
| `visor.stl` | 1 | Black | Black | Yes |
| `heart.stl` | 1 | Translucent or natural | Translucent or natural | Yes |
| `ear_usb.stl` | 1 | Light blue | Pink | Yes |
| `ear_button.stl` | 1 | Light blue | Pink | Yes |
| `button_cap.stl`, `button_plug.stl` | 1 each | Light blue | Pink | No |
| `stem.stl` | 2 | Light blue | Pink | No |
| `ball.stl` | 2 | Light blue | Pink | No |
| `bow.stl` | 1, pink robot only | - | Pink | Yes |

**Print `visor`, `chassis` and `base` first.** They are quick to redo and show whether the screen, ESP32, charger, battery and switch really fit, before you spend 5 hours on the head.

## Also needed per robot

- 12 self-tapping screws, M2.5 x 8 mm
- 2 cable ties, 2.5 mm wide
- 6 x 6 mm push button, 5 mm tall (only if you want the ear button)
- Double-sided foam tape, a little super glue, hot glue

## Assembly

Test the electronics on the breadboard first. Keep the battery disconnected until the last step.

1. **Visor and screen.** Glue the visor into the front of the head. Rest the OLED in the square pocket behind it, glass forward. Switch the screen on, move it until the whole picture shows, then fix the board edges with hot glue.
2. **Touch sensor.** Press the TTP223B flat into the square pocket under the top of the head, sensing side up, with thin double-sided tape and no air gap. The plastic there is 1 to 1.8 mm thick. Tap the head to test before going on.
3. **Antennas.** Glue the stems into the two holes, turning each until its collar sits flush. Push on the balls.
4. **Button ear.** Put the cap in from the back, then the push button, then the plug with the wires through its slots. Slide the plug until the cap clicks nicely, then glue the plug. Glue this ear on the robot's right side.
5. **USB ear.** Push it into the robot's left side without glue. Pull it off to reach the ESP32's Micro-USB port for programming.
6. **Heart.** Glue the heart into the body from the inside and push the 5 mm LED into its socket.
7. **Head to body.** Join them with 4 screws from inside the body.
8. **Chassis.** Tie the ESP32 to the three ribs with 2 cable ties, Micro-USB towards the robot's left ear. Slide the charger into its rails with USB-C to the back. Tape the boost board to the back of the upright plate. The buzzer goes on the deck.
9. **Base.** Push the switch in from below. Lay the battery in its tray on foam tape, then fix the chassis on the four posts with 4 screws. No screw or sharp solder joint may touch the battery.
10. **Close.** Plug in the head wires, slide everything up from below and fit the last 4 screws. Leave about 12 cm of wire to the head so the base can come out again.

Follow the wiring and bring-up tests in the power system design before you close the body.

## Good to know

- The USB-C port opening passes a normal cable plug up to 13 x 7.5 mm. Thicker plugs will not fit.
- Watch the charger's temperature on the first charge. It makes about 1.3 W of heat, and PLA softens near 60 °C. PETG is the safer choice for `chassis`.
- The heart is lit by the ordinary 5 mm LED from the spec. The antennas are not lit. Each ball and stem is hollow, with room for a 3 mm LED and thin wires if you want to add that later.
