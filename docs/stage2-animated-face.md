# EmotionSync stage 2: animated face

Dec 29, 2026

Stage 2 replaces the test screen with a living face: ten expressions that blend into each other, natural blinking, wandering eyes and reactions to touch. Wi-Fi is not used yet.

## Wiring

The wiring is the same as in the [stage 1 guide](stage1-wiring-upload-test.md), and so are the board and the libraries.

## Upload

Run stage 1 first. If its seven tests pass, any problem you see here comes from the face code and not from a wire.

1. Unzip `EmotionSync_stage2.zip` and open `EmotionSync_stage2/EmotionSync/EmotionSync.ino`. The inner folder must keep the name `EmotionSync`.
2. In `config.h`, set `ROBOT_ID` for this robot. If stage 1 made you change another setting there, make the same change here.
3. Choose **ESP32 Dev Module**, set **Tools > Partition Scheme > Minimal SPIFFS (min_spiffs)**, and your port, then click **Upload**.
4. Open the Serial Monitor at **115200 baud** and press **EN** once.

## Commands in the Serial Monitor

Type a character and press Enter.

| Type | What happens |
| --- | --- |
| `0` to `9` | Shows one expression until you choose another: 0 neutral, 1 happy, 2 sad, 3 angry, 4 surprised, 5 excited, 6 sleepy, 7 curious, 8 worried, 9 love |
| `t` | Tour: all ten expressions, 3 seconds each |
| `b` | Blinks now |

## Tests and expected results

Stage 2 passes when all eight tests give the expected result on your hardware.

| Test | What to do | Expected result |
| --- | --- | --- |
| 1. Idle face | Watch for 30 seconds | Neutral face that blinks every 2 to 6 seconds and looks around |
| 2. Expressions | Type `t` | Ten different faces that match the expressions picture |
| 3. Transitions | Watch the changes in the tour | Each face slides into the next in about 0.3 seconds, without flicker |
| 4. Short touch | Tap the pad | Surprised for half a second, happy for 3 seconds, then the earlier face |
| 5. Long touch | Hold for 1 second | Heart eyes for 4 seconds, happy for 1.5 seconds, then the earlier face |
| 6. Return to the lasting face | Type `2`, then tap the pad | The reaction plays and the face goes back to sad |
| 7. Spontaneous expression | Type `0` and wait up to 45 seconds | Happy, curious, sleepy or surprised for 2.5 seconds, then neutral |
| 8. Heartbeat | Watch the LED during a tour | The double beat never pauses |

## Troubleshooting

| What you see | What to do |
| --- | --- |
| Blank display or no touch | Upload stage 1 again and use its troubleshooting table |
| Typing does nothing | Set the Serial Monitor to 115200 baud and press Enter after the character |
| Face looks jerky | Send me the `[STATUS]` lines. The longest loop should be a few tens of milliseconds |
| Eyes or mouth cut off at one edge | Tell me. The display may use an SH1106 chip instead of an SSD1306 |

## How the face works

Each expression is a row of numbers in `face_animation.h`: eye size, eyelids, brows and mouth. The engine slides from one row to the next, so any face can blend into any other. To change a face, edit its row. Blink, eye-movement and spontaneous timings are in `config.h`.

| File | Compared with stage 1 |
| --- | --- |
| `face_animation.h` | New: expressions, blinking, eye movement, reactions |
| `emotion_types.h` | New: the ten emotions, for later use by MQTT |
| `EmotionSync.ino` | Rewritten: face, touch reactions, commands |
| `display_manager.h` | Test screen removed; frame timing added |
| `config.h` | Face timings added; 25 pictures per second |
| `input_manager.h`, `led_manager.h` | Unchanged |

The firmware compiles on ESP32 board package 3.3.13 and 4.0.0. The face was drawn and tested on a PC, including 10 simulated minutes of idling. It has not run on a real ESP32.
