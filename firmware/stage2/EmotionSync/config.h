// config.h - all settings that you may need to change are in this file.
#pragma once
#include <Arduino.h>

// ---------- Identity ----------
// Both robots run the same firmware. Set 'A' on one robot and 'B' on the other.
constexpr char ROBOT_ID = 'A';

// ---------- Pins (identical on both robots) ----------
constexpr uint8_t PIN_OLED_SDA = 21;
constexpr uint8_t PIN_OLED_SCL = 22;
constexpr uint8_t PIN_TOUCH    = 27;
constexpr uint8_t PIN_LED      = 26;
// Reserved for later stages, not used yet:
//   GPIO 25 = optional push button, GPIO 34 = battery sensing.

// ---------- OLED ----------
constexpr int16_t  OLED_WIDTH        = 128;
constexpr int16_t  OLED_HEIGHT       = 64;
constexpr uint32_t OLED_I2C_HZ       = 400000;  // SSD1306 maximum I2C speed
constexpr uint32_t OLED_FRAME_MS     = 40;      // 25 pictures per second
constexpr uint32_t OLED_RETRY_MS     = 2000;    // how often to look for a missing OLED

// ---------- Touch (TTP223) ----------
// Factory setting of the common module: output HIGH while touched.
constexpr bool     TOUCH_ACTIVE_HIGH  = true;
constexpr uint32_t TOUCH_STARTUP_MS   = 1000;   // the TTP223 needs about 0.5 s after power-on
constexpr uint32_t TOUCH_DEBOUNCE_MS  = 30;
constexpr uint32_t TOUCH_LONG_MS      = 800;

// ---------- Heartbeat LED ----------
constexpr uint32_t LED_PWM_HZ         = 5000;
constexpr uint8_t  LED_PWM_BITS       = 12;
constexpr uint32_t LED_BEAT_PERIOD_MS = 1400;   // one "lub-dub" every 1.4 s
constexpr float    LED_MIN_LEVEL      = 0.12f;  // never fully off while powered
constexpr float    LED_MAX_LEVEL      = 0.90f;

// ---------- Face ----------
constexpr uint32_t FACE_TRANSITION_MS     = 300;    // change from one expression to the next
constexpr uint32_t FACE_BLINK_MIN_MS      = 2000;   // pause between blinks
constexpr uint32_t FACE_BLINK_MAX_MS      = 6000;
constexpr uint32_t FACE_GAZE_MIN_MS       = 900;    // pause between eye movements
constexpr uint32_t FACE_GAZE_MAX_MS       = 3500;
constexpr uint32_t FACE_SPONTANEOUS_MIN_MS = 20000; // pause between spontaneous expressions
constexpr uint32_t FACE_SPONTANEOUS_MAX_MS = 45000;
constexpr uint32_t FACE_SPONTANEOUS_SHOW_MS = 2500; // how long a spontaneous expression lasts

// ---------- Serial Monitor ----------
constexpr uint32_t SERIAL_BAUD        = 115200;
constexpr uint32_t STATUS_PRINT_MS    = 5000;
