// EmotionSync - Stage 3: BLE Wi-Fi setup and over-the-air updates.
//
// Board:     "ESP32 Dev Module" (esp32 by Espressif Systems, 3.x or 4.x),
//            Partition Scheme: Minimal SPIFFS (min_spiffs) - needed for the
//            BLE + Wi-Fi + TLS headroom; the DOIT DevKit V1 board definition
//            used for stages 1-2 has no partition-scheme option.
// Libraries: NimBLE-Arduino, Adafruit SH110X, Adafruit GFX Library, Adafruit BusIO
//
// Nothing in loop() waits: every module checks the clock and returns. The
// robot ID and Wi-Fi credentials are never compiled in (see config.h);
// MQTT and the rest of the message protocol are not built yet.
//
// Serial Monitor commands (115200 baud):
//   0-9  show one expression until you choose another
//   t    tour: show all ten expressions, 3 s each
//   b    blink now

#include "config.h"
#include "settings_store.h"
#include "wifi_manager.h"
#include "ota_manager.h"
#include "mqtt_manager.h"
#include "ble_manager.h"
#include "display_manager.h"
#include "emotion_types.h"
#include "face_animation.h"
#include "input_manager.h"
#include "led_manager.h"
#include "settings_menu.h"

#if ESP_ARDUINO_VERSION_MAJOR < 3
#error "Please update 'esp32 by Espressif Systems' to 3.x or newer in Boards Manager."
#endif

constexpr uint32_t TOUR_STEP_MS = 3000;

SettingsStore settings;
WifiManager wifi;
OtaManager ota;
MqttManager mqtt;
BleManager ble;
DisplayManager display;
FaceAnimation face;
InputManager input;
LedManager led;
SettingsMenu menu;

bool tourActive = false;
uint8_t tourIndex = 0;
uint32_t tourStepStart = 0;
uint32_t longestLoopMs = 0;
uint32_t lastStatusPrint = 0;
bool bootConfirmed = false;
uint32_t touchDotUntil = 0;
uint32_t lastActivityAt = 0;
bool asleep = false;

void wakeUp() {
  lastActivityAt = millis();
  if (!asleep) return;
  asleep = false;
  face.setExpression(Emotion::Neutral);
  Serial.println("[FACE] waking up");
}

void sleepIfIdle() {
  if (asleep || millis() - lastActivityAt < IDLE_SLEEP_MS) return;
  if (menu.isOpen() || ble.isCentralConnected() || ota.isBusy() || input.isTouched()) return;
  asleep = true;
  tourActive = false;
  face.setExpression(Emotion::Sleepy);
  Serial.println("[FACE] idle, going to sleep");
}

void showLasting(Emotion emotion) {
  face.setExpression(emotion);
  Serial.printf("[FACE] %s\n", emotionName(emotion));
}

// A small dot at the top of the screen and a glance toward the sensor, on
// every touch action, menu open or not (item 7 of the feature list).
void drawTouchDot(Adafruit_GFX& canvas) {
  if (touchDotUntil == 0 || int32_t(millis() - touchDotUntil) >= 0) return;
  canvas.fillCircle(OLED_WIDTH / 2, 3, 2, SH110X_WHITE);
}

// A bottom bar that fills while the finger is held toward the Settings
// threshold, so it is clear the hold is still counting after the face
// reaction ends.
void drawHoldProgress(Adafruit_GFX& canvas) {
  const uint32_t held = input.heldMs();
  if (held < TOUCH_HOLD_BAR_START_MS || held >= TOUCH_MENU_MS) return;
  const int16_t barW = OLED_WIDTH - 8;
  const int16_t fill = int16_t(uint64_t(barW) * held / TOUCH_MENU_MS);
  canvas.fillRect(0, OLED_HEIGHT - 12, OLED_WIDTH, 12, SH110X_BLACK);
  canvas.drawRect(4, OLED_HEIGHT - 8, barW, 6, SH110X_WHITE);
  canvas.fillRect(4, OLED_HEIGHT - 8, fill, 6, SH110X_WHITE);
  canvas.setTextSize(1);
  canvas.setTextColor(SH110X_WHITE);
  canvas.setCursor(4, OLED_HEIGHT - 18);
  canvas.print(menu.isOpen() ? "Keep holding: close" : "Keep holding: Settings");
}

void handleTouch() {
  static const FaceAnimation::Step shortReaction[] = {
      {Emotion::Surprised, 500}, {Emotion::Happy, 3000}};
  static const FaceAnimation::Step longReaction[] = {
      {Emotion::Love, 4000}, {Emotion::Happy, 1500}};

  const TouchEvent event = input.update();
  if (event == TouchEvent::Pressed) {
    wakeUp();
    touchDotUntil = millis() + TOUCH_DOT_MS;
    face.glanceToward(TOUCH_GAZE_X, TOUCH_GAZE_Y, TOUCH_GAZE_HOLD_MS);
  }

  switch (event) {
    case TouchEvent::ShortTouch:
      if (menu.isOpen()) {
        menu.registerTap();
      } else {
        static uint32_t lastTapAt = 0;
        static uint8_t tapCount = 0;
        const uint32_t now = millis();
        tapCount = (lastTapAt && now - lastTapAt <= TOUCH_EMOTION_TAP_MS) ? tapCount + 1 : 1;
        lastTapAt = now;
        if (tapCount >= 3) {
          tapCount = 0;
          tourActive = false;
          static uint8_t nextEmotion = 0;
          showLasting(Emotion(nextEmotion));
          nextEmotion = (nextEmotion + 1) % EMOTION_COUNT;
        } else {
          Serial.println("[TOUCH] Short touch: surprised, then happy");
          face.playReaction(shortReaction, 2);
          mqtt.sendEvent("touch:short");
        }
      }
      break;
    case TouchEvent::LongTouch:
      if (!menu.isOpen()) {
        Serial.println("[TOUCH] Long touch: love, then happy");
        face.playReaction(longReaction, 2);
        mqtt.sendEvent("touch:long");
      }
      break;
    case TouchEvent::MenuHold:
      menu.toggle();
      Serial.println(menu.isOpen() ? "[TOUCH] Menu hold: Settings open"
                                    : "[TOUCH] Menu hold: Settings closed");
      break;
    default:
      break;
  }
}

// The paired bot's own reaction, never its exact expression (project rule:
// a reaction is never sent on as a new emotion) - a touch there shows up
// here as its own short, distinct reaction instead of a mirrored face.
void handlePeerEvents() {
  const String event = mqtt.takeInboundEvent();
  if (event.length() == 0) return;
  wakeUp();
  static const FaceAnimation::Step peerShort[] = {
      {Emotion::Curious, 800}, {Emotion::Happy, 1200}};
  static const FaceAnimation::Step peerLong[] = {
      {Emotion::Love, 1500}, {Emotion::Happy, 1200}};
  if (event == "touch:long") {
    Serial.println("[MQTT] Peer touched (long): love, then happy");
    face.playReaction(peerLong, 2);
  } else if (event == "touch:short") {
    Serial.println("[MQTT] Peer touched (short): curious, then happy");
    face.playReaction(peerShort, 2);
  }
}

void handleSerial() {
  if (!Serial.available()) return;
  const char key = char(Serial.read());
  wakeUp();
  if (key >= '0' && key <= '9') {
    tourActive = false;
    showLasting(Emotion(key - '0'));
  } else if (key == 't') {
    tourActive = true;
    tourIndex = 0;
    tourStepStart = millis();
    showLasting(Emotion::Neutral);
  } else if (key == 'b') {
    face.blinkEyes();
  }
}

void updateTour() {
  if (!tourActive || millis() - tourStepStart < TOUR_STEP_MS) return;
  tourStepStart = millis();
  tourIndex++;
  if (tourIndex < EMOTION_COUNT) {
    showLasting(Emotion(tourIndex));
  } else {
    tourActive = false;
    showLasting(Emotion::Neutral);
  }
}

// Replaces the normal face while a phone is connected over BLE: a distinct
// icon (not one of the ten emotions) and one line of live status at the
// bottom. The robot is always advertising, but this screen (and the
// passkey) only appear once someone actually connects.
void drawSetupScreen(Adafruit_GFX& canvas, const String& status, uint32_t passkey) {
  canvas.setTextWrap(false);
  canvas.setTextSize(1);
  canvas.setTextColor(SH110X_WHITE);
  canvas.drawRect(0, 0, OLED_WIDTH, OLED_HEIGHT, SH110X_WHITE);

  canvas.setCursor(7, 6);
  canvas.print("Bluetooth setup");

  // A simple antenna glyph stands in for a Bluetooth icon on this 1-bit display.
  const int16_t cx = OLED_WIDTH / 2;
  canvas.drawLine(cx, 20, cx, 40, SH110X_WHITE);
  canvas.drawLine(cx, 20, cx - 6, 26, SH110X_WHITE);
  canvas.drawLine(cx, 20, cx + 6, 26, SH110X_WHITE);
  canvas.drawLine(cx, 40, cx - 6, 34, SH110X_WHITE);
  canvas.drawLine(cx, 40, cx + 6, 34, SH110X_WHITE);
  canvas.fillCircle(cx, 30, 2, SH110X_WHITE);

  if (passkey) {
    canvas.setCursor(28, 46);
    canvas.printf("Passkey %06lu", (unsigned long)passkey);
  }

  canvas.setCursor(4, 56);
  canvas.print(status);
}

// Takes over the whole screen during an OTA update, even if the phone that
// started it has since disconnected: a cute sleepy face (the robot is
// "resting" while new firmware goes in) plus the live download/verify
// status at the bottom, so it's never left showing a frozen face or a
// stale Bluetooth screen while it's busy.
void drawUpdatingScreen(Adafruit_GFX& canvas, const String& status) {
  canvas.setTextWrap(false);
  canvas.setTextSize(1);
  canvas.setTextColor(SH110X_WHITE);
  canvas.drawRect(0, 0, OLED_WIDTH, OLED_HEIGHT, SH110X_WHITE);

  canvas.setCursor(16, 6);
  canvas.print("Updating firmware");

  // Sleepy face: two closed, curved eyes and a small content smile.
  const int16_t cx = OLED_WIDTH / 2;
  const int16_t eyeY = 28;
  for (int16_t dx = -4; dx <= 4; dx++) {
    const int16_t bow = (16 - dx * dx) / 6;  // a shallow downward arc
    canvas.drawPixel(cx - 16 + dx, eyeY + bow, SH110X_WHITE);
    canvas.drawPixel(cx + 16 + dx, eyeY + bow, SH110X_WHITE);
  }
  canvas.drawLine(cx - 6, eyeY + 14, cx - 2, eyeY + 17, SH110X_WHITE);
  canvas.drawLine(cx - 2, eyeY + 17, cx + 6, eyeY + 12, SH110X_WHITE);

  // Drifting "Z"s to read as sleeping, each appearing and floating up in
  // its own slow cycle so it feels alive rather than static.
  for (uint8_t i = 0; i < 3; i++) {
    const uint32_t cycle = (millis() / 20 + i * 900) % 2700;
    if (cycle > 1800) continue;
    const int16_t zx = cx + 20 + i * 7;
    const int16_t zy = eyeY - 10 - int16_t(cycle / 60);
    canvas.setCursor(zx, zy);
    canvas.print('z');
  }

  canvas.setCursor(4, 56);
  canvas.print(status);
}

void printStatus() {
  const uint32_t now = millis();
  if (now - lastStatusPrint < STATUS_PRINT_MS) return;
  lastStatusPrint = now;
  Serial.printf("[STATUS] up %lu s | OLED %s | touch %s | face %s | wifi %d | mqtt %s | paired %s | free heap %lu | longest loop %lu ms\n",
                (unsigned long)(now / 1000), display.isOnline() ? "ok" : "MISSING",
                input.isReady() ? "ready" : "WAITING", emotionName(face.shownExpression()),
                int(wifi.state()), mqtt.isConnected() ? "up" : "down",
                settings.hasPairedBot() ? (mqtt.isPeerOnline() ? "yes(online)" : "yes(offline)") : "no",
                (unsigned long)ESP.getFreeHeap(), (unsigned long)longestLoopMs);
  longestLoopMs = 0;
}

void setup() {
  Serial.begin(SERIAL_BAUD);
  OtaManager::otaBootCheck();  // rolls back by itself if the last boot never got this far before

  settings.begin();
  lastActivityAt = millis();
  Serial.printf("\n[BOOT] EmotionSync stage 3, robot %lu, firmware %s, ESP32 core %s\n",
                (unsigned long)settings.robotId(), FIRMWARE_VERSION, ESP_ARDUINO_VERSION_STR);

  // The LED starts first, so that it shows power even if something else fails.
  if (!led.begin()) Serial.println("[LED] PWM setup failed");
  input.begin();
  display.begin();
  face.begin();
  ble.begin(settings, wifi, ota, mqtt);

  wifi.begin(settings);
  wifi.connectFromSaved();
  mqtt.begin(settings, wifi);

  Serial.println("[HELP] Type 0-9 for one expression, t for a tour, b for a blink");
  Serial.printf("[HELP] Bluetooth is always on: look for \"emoBot%lu\" and enter the passkey shown here\n",
                (unsigned long)settings.robotId());
}

void loop() {
  const uint32_t loopStart = millis();

  led.update();
  handleTouch();
  menu.update(settings);
  handlePeerEvents();
  handleSerial();
  sleepIfIdle();
  updateTour();
  wifi.update();
  ble.update();
  face.updateFaceAnimation();

  if (display.beginFrame()) {
    // OTA takes over the screen even if the phone that started it has
    // since disconnected: the download/flash keeps running regardless.
    if (ota.isBusy()) {
      drawUpdatingScreen(display.canvas(), ota.status());
    } else {
      // A 10 s hold opens Settings from any screen, phone connected or not.
      if (menu.isOpen()) {
        menu.draw(display.canvas(), settings, wifi);
      } else if (ble.isCentralConnected()) {
        drawSetupScreen(display.canvas(), ble.statusForDisplay(), ble.lastPasskey());
      } else {
        face.draw(display.canvas());
      }
      drawTouchDot(display.canvas());
      drawHoldProgress(display.canvas());
    }
    display.endFrame();
  }

  if (!bootConfirmed && display.isOnline()) {
    bootConfirmed = true;
    OtaManager::otaBootConfirmed();
    Serial.println("[OTA] Boot confirmed healthy");
  }

  printStatus();

  const uint32_t took = millis() - loopStart;
  if (took > longestLoopMs) longestLoopMs = took;
  delay(1);  // gives the ESP32 system tasks time to run
}
