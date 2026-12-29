// config.h - all settings that you may need to change are in this file.
#pragma once
#include <Arduino.h>

// ---------- Identity ----------
// Both robots run the same firmware and the same .bin (OTA makes it public),
// so the robot ID, Wi-Fi SSID and Wi-Fi password are never compile-time
// constants: they live in NVS (settings_store.h) and are set from the phone
// over BLE. DEFAULT_ROBOT_ID is only used the very first time, before any
// setup has run.
constexpr char DEFAULT_ROBOT_ID = 'A';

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
constexpr uint32_t OLED_I2C_HZ       = 400000;  // SH1106 maximum I2C speed
constexpr uint32_t OLED_FRAME_MS     = 40;      // 25 pictures per second
constexpr uint32_t OLED_RETRY_MS     = 2000;    // how often to look for a missing OLED

// ---------- Touch (TTP223) ----------
// Factory setting of the common module: output HIGH while touched.
constexpr bool     TOUCH_ACTIVE_HIGH  = true;
constexpr uint32_t TOUCH_STARTUP_MS   = 1000;   // the TTP223 needs about 0.5 s after power-on
constexpr uint32_t TOUCH_DEBOUNCE_MS  = 30;
constexpr uint32_t TOUCH_LONG_MS      = 800;
constexpr uint32_t TOUCH_SETUP_MS     = 5000;   // hold this long to enter BLE Wi-Fi setup

// ---------- BLE Wi-Fi setup ----------
// Must match webpage/index.html exactly: it is the only other place these
// UUIDs are written down.
constexpr const char* BLE_SETUP_SERVICE   = "7e1a0001-9c3e-4a2d-8f1b-c4d5e6f7a8b9";
constexpr const char* BLE_CHAR_SCAN_LIST  = "7e1a0002-9c3e-4a2d-8f1b-c4d5e6f7a8b9";
constexpr const char* BLE_CHAR_SSID       = "7e1a0003-9c3e-4a2d-8f1b-c4d5e6f7a8b9";
constexpr const char* BLE_CHAR_PASSWORD   = "7e1a0004-9c3e-4a2d-8f1b-c4d5e6f7a8b9";
constexpr const char* BLE_CHAR_ROBOT_ID   = "7e1a0005-9c3e-4a2d-8f1b-c4d5e6f7a8b9";
constexpr const char* BLE_CHAR_STATUS     = "7e1a0006-9c3e-4a2d-8f1b-c4d5e6f7a8b9";
constexpr const char* BLE_CHAR_FW_VERSION = "7e1a0007-9c3e-4a2d-8f1b-c4d5e6f7a8b9";
constexpr const char* BLE_CHAR_UPDATE     = "7e1a0008-9c3e-4a2d-8f1b-c4d5e6f7a8b9";
constexpr const char* BLE_CHAR_WIFI_INFO  = "7e1a0009-9c3e-4a2d-8f1b-c4d5e6f7a8b9";
constexpr uint32_t BLE_SETUP_TIMEOUT_MS   = 180000;  // give up advertising after 3 minutes idle
constexpr const char* FIRMWARE_VERSION    = "3.1.1";

// ---------- Wi-Fi ----------
constexpr uint32_t WIFI_CONNECT_TIMEOUT_MS = 15000;
constexpr uint32_t WIFI_RETRY_MS           = 30000;  // how often to retry after a failed connect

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
