// config.h - all settings that you may need to change are in this file.
#pragma once
#include <Arduino.h>

// ---------- Identity ----------
// Both robots run the same firmware and the same .bin (OTA makes it public).
// The robot ID is derived from the chip's own MAC (settings_store.h), never
// chosen or compiled in. Wi-Fi and pairing credentials live in NVS only.

// ---------- Pins (identical on both robots) ----------
constexpr uint8_t PIN_OLED_SDA = 21;
constexpr uint8_t PIN_OLED_SCL = 22;
constexpr uint8_t PIN_TOUCH    = 27;
constexpr uint8_t PIN_LED      = 26;
constexpr uint8_t PIN_VIBRATION = 25;  // vibration motor through a transistor (or a buzzer module); nothing happens if none is fitted
constexpr uint8_t PIN_MENU_BUTTON = 14;  // push button between this pin and 3V3 (active high); opens/closes Settings
constexpr uint32_t MENU_BUTTON_DEBOUNCE_MS = 20;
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
constexpr uint32_t TOUCH_MENU_MS      = 5000;  // hold this long to open/close Settings
constexpr uint32_t TOUCH_HOLD_BAR_START_MS = 1500;  // progress bar appears after this long
constexpr uint32_t IDLE_SLEEP_MS = 120000;  // no touch/message for this long: sleepy face
constexpr uint32_t TOUCH_EMOTION_TAP_MS = 800;  // max gap between taps of the 3-tap emotion change
constexpr uint32_t TOUCH_TAP_GROUP_MS = 400;  // taps closer together than this count as one group
// The TTP223 periodically recalibrates its own baseline, which can drop its
// output for a moment even mid-touch. Without this, that moment reads as a
// release, and a sustained hold restarts the Long/Menu timers from zero -
// so holding for the full 10 s can otherwise never fire. A new press within
// this long after a release is treated as the same continuous hold.
constexpr uint32_t TOUCH_HOLD_GRACE_MS = 600;

// Feedback on every touch (item 7 of the feature list): a dot at the top of
// the screen, and the face glancing toward the sensor. The sensor sits below
// the display, so the default glance is downward; adjust to match the build.
constexpr uint32_t TOUCH_DOT_MS       = 400;
constexpr float    TOUCH_GAZE_X       = 0.0f;
constexpr float    TOUCH_GAZE_Y       = 6.0f;
constexpr uint32_t TOUCH_GAZE_HOLD_MS = 600;

// ---------- BLE setup (always advertising, passkey-protected) ----------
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
constexpr const char* BLE_CHAR_BOT_PASSWORD = "7e1a000a-9c3e-4a2d-8f1b-c4d5e6f7a8b9";
constexpr const char* BLE_CHAR_BROKER     = "7e1a000b-9c3e-4a2d-8f1b-c4d5e6f7a8b9";
constexpr const char* BLE_CHAR_PAIR       = "7e1a000c-9c3e-4a2d-8f1b-c4d5e6f7a8b9";
constexpr const char* BLE_CHAR_PAIR_INFO  = "7e1a000d-9c3e-4a2d-8f1b-c4d5e6f7a8b9";
constexpr const char* BLE_CHAR_MESSAGE    = "7e1a000e-9c3e-4a2d-8f1b-c4d5e6f7a8b9";  // write: text for the partner's inbox
constexpr const char* BLE_CHAR_SPECIAL    = "7e1a000f-9c3e-4a2d-8f1b-c4d5e6f7a8b9";  // read/write: birthday, anniversary, name, tz

// Secret Message Inbox and Special Day Surprises.
constexpr uint8_t  INBOX_MAX            = 5;
constexpr uint8_t  MESSAGE_MAX_LEN      = 80;      // ASCII only: the OLED font has no emoji
constexpr uint32_t DRAWING_MS = 20000;  // how long a partner's drawing stays on screen
constexpr uint32_t CELEBRATION_MS       = 10000;
constexpr const char* FIRMWARE_VERSION    = "3.5.0";
constexpr const char* FIRMWARE_BUILD      = __DATE__ " " __TIME__;  // stamped at compile time, so every build is distinguishable
constexpr const char* MANIFEST_URL        = "https://adityak1911.github.io/Emosync/manifest.json";
constexpr uint32_t FIRST_UPDATE_CHECK_MS  = 90UL * 1000;             // first automatic update check, after boot
constexpr uint32_t UPDATE_CHECK_MS        = 6UL * 60 * 60 * 1000;    // then every 6 hours

// ---------- MQTT bot-to-bot link (Phase 3) ----------
// The broker host/port are not secret by themselves; the username and
// password are, so all four are only ever set over BLE into NVS (like
// Wi-Fi), never compiled in. Port 8883 is MQTTS (TLS) - the project rule
// is TLS checks stay on for anything that crosses the open internet.
constexpr uint16_t MQTT_DEFAULT_PORT   = 8883;
constexpr uint32_t MQTT_RECONNECT_MS   = 5000;
constexpr uint32_t MQTT_PRESENCE_MS    = 15000;  // how often to tell the peer "I'm here"

// ---------- Wi-Fi ----------
constexpr uint32_t WIFI_CONNECT_TIMEOUT_MS = 15000;
constexpr uint32_t WIFI_RETRY_MS           = 30000;  // how often to retry after a failed connect

// ---------- Heartbeat LED ----------
constexpr uint32_t LED_PWM_HZ         = 5000;
constexpr uint8_t  LED_PWM_BITS       = 12;
constexpr uint32_t STARTUP_GLOW_MS = 60000;    // LED glows steadily after power-up until online, for at most this long
constexpr uint32_t LED_BEAT_PERIOD_MS = 1400;   // one "lub-dub" every 1.4 s
constexpr float    LED_MIN_LEVEL      = 0.12f;  // never fully off while powered
constexpr float    LED_MAX_LEVEL      = 0.90f;
constexpr float    LED_ASLEEP_LEVEL   = 0.04f;  // dimmed heart while asleep / partner away
constexpr float    LED_OFFLINE_MAX_LEVEL = 0.30f;
constexpr uint32_t LED_OFFLINE_PERIOD_MS = 6000;  // slow fade while the partner is offline

// Features that use the bot-to-bot link.
constexpr uint32_t TOGETHER_WINDOW_MS   = 4000;   // both touched within this: Together Mode
constexpr uint32_t TOGETHER_COOLDOWN_MS = 15000;
constexpr uint32_t DANCE_MS             = 8000;
constexpr uint32_t LOVE_OVERLAY_MS      = 2500;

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
