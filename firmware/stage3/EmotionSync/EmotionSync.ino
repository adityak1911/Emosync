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
#include "overlays.h"
#include "pomodoro.h"
#include <mbedtls/base64.h>
#include "inbox.h"
#include "special_days.h"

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
Inbox inbox;
SpecialDays special;

bool tourActive = false;
uint8_t tourIndex = 0;
uint32_t tourStepStart = 0;
uint32_t longestLoopMs = 0;
uint32_t lastStatusPrint = 0;
bool bootConfirmed = false;
uint32_t touchDotUntil = 0;
uint32_t lastActivityAt = 0;
bool asleep = false;
Overlays overlays;
static Pomodoro pomodoro;
uint32_t danceUntil = 0;
Emotion danceRestore = Emotion::Neutral;
bool localTouched = false;
bool peerTouched = false;
uint32_t localTouchAt = 0;
uint32_t peerTouchAt = 0;
uint32_t togetherCooldownUntil = 0;
uint8_t pendingLoveTaps = 0;
uint32_t loveTapDeadline = 0;

bool paired() { return settings.hasPairedBot(); }

// True only while the partner can actually be reached. Otherwise the bot behaves on its own:
// touches change its own face instead of sending love codes into nothing.
bool linked() { return paired() && mqtt.isConnected() && mqtt.isPeerOnline(); }

void stopDance() {
  if (!danceUntil) return;
  danceUntil = 0;
  face.setDance(false);
  face.setExpression(danceRestore);
}

void wakeUp() {
  lastActivityAt = millis();
  if (!asleep) return;
  asleep = false;
  face.setExpression(Emotion::Neutral);
  Serial.println("[FACE] waking up");
}

void sleepIfIdle() {
  if (asleep || millis() - lastActivityAt < IDLE_SLEEP_MS) return;
  if (menu.isOpen() || ble.isCentralConnected() || ota.isBusy() || input.isTouched() || pomodoro.active()) return;
  asleep = true;
  tourActive = false;
  face.setExpression(Emotion::Sleepy);
  Serial.println("[FACE] idle, going to sleep");
}

void showLasting(Emotion emotion) {
  face.setExpression(emotion);
  Serial.printf("[FACE] %s\n", emotionName(emotion));
}

void cycleEmotion() {
  static uint8_t next = 0;
  tourActive = false;
  stopDance();
  showLasting(Emotion(next));
  next = (next + 1) % EMOTION_COUNT;
}

void startDance() {
  if (danceUntil) return;
  tourActive = false;
  danceRestore = face.lastingExpression();
  face.setExpression(Emotion::Excited);
  face.setDance(true);
  danceUntil = millis() + DANCE_MS;
  overlays.showCaption("Dance party!", DANCE_MS);
  Serial.println("[DANCE] Dancing");
}

void updateDance() {
  if (danceUntil && int32_t(millis() - danceUntil) >= 0) stopDance();
}

// Goodnight Ritual: sleepy face, dimmed heart (LedMode::Asleep) until touched.
void goodnightNow() {
  stopDance();
  asleep = true;
  tourActive = false;
  lastActivityAt = millis();
  face.setExpression(Emotion::Sleepy);
  overlays.showCaption("Goodnight", 3000);
  led.play(Haptic::Goodnight);
  Serial.println("[GOODNIGHT] Sleeping");
}

// Together Mode: both bots were touched within TOGETHER_WINDOW_MS of each other.
void maybeTogether() {
  if (asleep || menu.isOpen() || !localTouched || !peerTouched) return;
  const uint32_t now = millis();
  if (int32_t(now - togetherCooldownUntil) < 0) return;
  const uint32_t gap = localTouchAt > peerTouchAt ? localTouchAt - peerTouchAt : peerTouchAt - localTouchAt;
  if (gap > TOGETHER_WINDOW_MS) return;
  togetherCooldownUntil = now + TOGETHER_COOLDOWN_MS;
  static const FaceAnimation::Step together[] = {{Emotion::Love, 3500}, {Emotion::Happy, 1500}};
  face.playReaction(together, 2);
  overlays.showFull(FullOverlay::Together, 3500);
  Serial.println("[TOGETHER] Both touched at the same time");
}

const MoodInfo* findMood(const String& name) {
  for (const MoodInfo& m : MOODS) if (name == m.name) return &m;
  return nullptr;
}

// Everything the partner can send us. Also used by the Serial test hook
// ("!love:kiss"), so every feature can be tried on one robot.
void handleInboundEvent(const String& ev) {
  const uint32_t now = millis();
  if (ev == "t") {  // touch beacon: only counts toward Together Mode
    peerTouched = true;
    peerTouchAt = now;
    maybeTogether();
    return;
  }
  if (pomodoro.active() && (ev.startsWith("msg:") || ev.startsWith("draw:") || ev.startsWith("draw2:"))) {
    Serial.println("[POMO] Ignored a message/picture from the partner while focusing");
    return;
  }
  wakeUp();
  if (ev.startsWith("pomo:start:")) {
    startPomodoro(uint8_t(ev.substring(11).toInt()), true);
    return;
  }
  if (ev == "pomo:stop") {
    if (pomodoro.active()) {
      pomodoro.partnerQuit();
      overlays.showCaption("Partner stopped", 3000);
      led.play(Haptic::Hug);
    }
    return;
  }
  if (ev.startsWith("love:")) {
    const String code = ev.substring(5);
    const FullOverlay kind = code == "heart" ? FullOverlay::Heart
                           : code == "miss"  ? FullOverlay::Miss
                           : code == "kiss"  ? FullOverlay::Kiss
                                             : FullOverlay::Hug;
    overlays.showFull(kind, LOVE_OVERLAY_MS);
    led.play(code == "heart" ? Haptic::Heartbeat : code == "miss" ? Haptic::Missing
           : code == "kiss" ? Haptic::Kiss : Haptic::Hug);
    Serial.printf("[LOVE] Partner sent: %s\n", code.c_str());
  } else if (ev.startsWith("mood:")) {
    const MoodInfo* m = findMood(ev.substring(5));
    if (!m) return;
    const FaceAnimation::Step reply[] = {{m->reply, 3000}};
    face.playReaction(reply, 1);
    char caption[24];
    snprintf(caption, sizeof(caption), "Partner: %s", m->name);
    playEmotionHaptic(m->reply == Emotion::Worried ? Emotion::Sad : m->reply);
    overlays.showCaption(caption, 4000);
    Serial.printf("[MOOD] Partner is %s\n", m->name);
  } else if (ev.startsWith("msg:")) {
    inbox.add(ev.substring(4));
    overlays.showCaption("New message!", 3000);
    led.play(Haptic::NewMessage);
    Serial.printf("[INBOX] New message (%u unread)\n", inbox.unreadCount());
  } else if (ev.startsWith("draw:")) {
    uint8_t bits[256];
    size_t n = 0;
    const String b64 = ev.substring(5);
    if (mbedtls_base64_decode(bits, sizeof(bits), &n, (const unsigned char*)b64.c_str(), b64.length()) == 0 &&
        n == sizeof(bits)) {
      overlays.setDrawing(bits);
      overlays.showFull(FullOverlay::Drawing, DRAWING_MS);
      led.play(Haptic::LoveReceived);
      Serial.println("[DRAW] Partner sent a drawing");
    }
  } else if (ev.startsWith("draw2:")) {  // full-screen 128x64 picture
    static uint8_t bits[1024];
    size_t n = 0;
    const String b64 = ev.substring(6);
    if (mbedtls_base64_decode(bits, sizeof(bits), &n, (const unsigned char*)b64.c_str(), b64.length()) == 0 &&
        n == sizeof(bits)) {
      overlays.setDrawing(bits, true);
      overlays.showFull(FullOverlay::Drawing, DRAWING_MS);
      led.play(Haptic::LoveReceived);
      Serial.println("[DRAW] Partner sent a full-screen drawing");
    }
  } else if (ev == "dance") {
    startDance();
    led.play(Haptic::Excited);
  } else if (ev == "goodnight") {
    goodnightNow();
  } else if (ev == "touch:long") {
    static const FaceAnimation::Step peerLong[] = {{Emotion::Love, 1500}, {Emotion::Happy, 1200}};
    face.playReaction(peerLong, 2);
  } else if (ev == "touch:short") {
    static const FaceAnimation::Step peerShort[] = {{Emotion::Curious, 800}, {Emotion::Happy, 1200}};
    face.playReaction(peerShort, 2);
  }
}

// Commands from the Settings menu: shared with the partner and shown here too.
static bool manualUpdateCheck = false;
// Pomodoro: start a focus timer, and tell the partner so it starts the same one.
void startPomodoro(uint8_t minutes, bool fromPartner) {
  if (minutes < 1 || minutes > 120) return;
  wakeUp();
  if (pomodoro.active()) {  // already running here: only note that the partner is running one too
    if (fromPartner) pomodoro.partnerStarted(minutes);
    return;
  }
  tourActive = false;
  stopDance();
  pomodoro.start(minutes, fromPartner || linked());
  if (!fromPartner && linked()) mqtt.sendEvent(String("pomo:start:") + minutes);
  char caption[24];
  snprintf(caption, sizeof(caption), "Pomodoro %u min", minutes);
  overlays.showCaption(caption, 3000);
  led.play(Haptic::Connected);
  Serial.printf("[POMO] Started %u min%s\n", minutes, fromPartner ? " (partner started it)" : "");
}

void stopPomodoro(bool tellPartner) {
  if (!pomodoro.active()) return;
  pomodoro.stop();
  if (tellPartner && linked()) mqtt.sendEvent("pomo:stop");
  overlays.showCaption("Pomodoro stopped", 3000);
  Serial.println("[POMO] Stopped");
}

void handleMenuCommand() {
  const String cmd = menu.takeCommand();
  if (cmd.length() == 0) return;
  wakeUp();
  if (cmd.startsWith("mood:")) {
    const MoodInfo* m = findMood(cmd.substring(5));
    if (!m) return;
    stopDance();
    showLasting(m->own);
    char caption[24];
    snprintf(caption, sizeof(caption), "Mood: %s", m->name);
    overlays.showCaption(caption, 2500);
    mqtt.sendEvent(cmd);
  } else if (cmd.startsWith("pomo:start:")) {
    startPomodoro(uint8_t(cmd.substring(11).toInt()), false);
  } else if (cmd == "pomo:stop") {
    stopPomodoro(true);
  } else if (cmd == "update") {  // Settings > Update firmware
    if (!wifi.isConnected()) {
      overlays.showCaption("No Wi-Fi", 3000);
    } else if (ota.isBusy()) {
      overlays.showCaption("Updating...", 3000);
    } else {
      manualUpdateCheck = true;
      overlays.showCaption("Checking update", 4000);
      ota.checkForUpdate();
    }
  } else if (cmd == "resetrobot") {
    settings.resetAll();
    NimBLEDevice::deleteAllBonds();  // every phone/laptop must enter a fresh passkey again
    Serial.println("[RESET] Settings and Bluetooth pairings erased, restarting");
    delay(300);
    ESP.restart();
  } else if (cmd == "forgetwifi") {
    wifi.disconnectAndStop();
    overlays.showCaption("Wi-Fi forgotten", 3000);
  } else if (cmd == "dance") {
    startDance();
    if (linked()) {
      mqtt.sendEvent("dance");  // the partner starts dancing too
    } else {
      overlays.showCaption("Dancing solo", 3000);  // nobody to dance with right now
    }
  } else if (cmd == "goodnight") {
    goodnightNow();
    mqtt.sendEvent("goodnight");
  }
}

// With a partner paired, taps are Secret Love Codes; the 3-tap emotion change
// moves to 4 taps. Without one, taps work as before (3 taps = next emotion).
void updateLoveTaps() {
  if (!pendingLoveTaps || int32_t(millis() - loveTapDeadline) < 0) return;
  const uint8_t taps = pendingLoveTaps;
  pendingLoveTaps = 0;
  if (taps >= 4) {
    cycleEmotion();
    return;
  }
  static const char* const codes[] = {"", "heart", "miss", "kiss"};
  static const char* const labels[] = {"", "Sent: Heart", "Sent: Miss you", "Sent: Kiss"};
  mqtt.sendEvent(String("love:") + codes[taps]);
  overlays.showCaption(labels[taps], 2000);
  Serial.printf("[LOVE] Sent %s\n", codes[taps]);
}

// Birthday and anniversary celebrations, plus the "tomorrow" reminders. The
// automatic messages land in the inbox like any other message. Waits until the
// robot is awake and idle, so a surprise is never missed or buried.
void handleSpecialDays() {
  if (asleep || menu.isOpen() || overlays.fullActive()) return;
  const SpecialDays::Event ev = special.takeEvent();
  if (ev == SpecialDays::Event::None) return;
  wakeUp();
  stopDance();
  const String who = special.name();
  static const FaceAnimation::Step party[] = {{Emotion::Excited, 4000}, {Emotion::Love, 3000}, {Emotion::Happy, 1500}};
  char text[MESSAGE_MAX_LEN + 1];
  switch (ev) {
    case SpecialDays::Event::Birthday:
      overlays.setLabel(who.c_str());
      overlays.showFull(FullOverlay::Birthday, CELEBRATION_MS);
      face.playReaction(party, 3);
      snprintf(text, sizeof(text), "Happy birthday %s!", who.c_str());
      inbox.add(text);
      Serial.println("[SPECIAL] Birthday");
      break;
    case SpecialDays::Event::Anniversary:
      overlays.setLabel(who.c_str());
      overlays.showFull(FullOverlay::Anniversary, CELEBRATION_MS);
      face.playReaction(party, 3);
      inbox.add("Happy anniversary!");
      Serial.println("[SPECIAL] Anniversary");
      break;
    case SpecialDays::Event::BirthdayEve:
      overlays.showCaption("Birthday tomorrow!", 6000);
      inbox.add("Tomorrow is the birthday!");
      Serial.println("[SPECIAL] Birthday is tomorrow");
      break;
    case SpecialDays::Event::AnniversaryEve:
      overlays.showCaption("Anniversary tomorrow!", 6000);
      inbox.add("Tomorrow is our anniversary!");
      Serial.println("[SPECIAL] Anniversary is tomorrow");
      break;
    default:
      break;
  }
}

// A blinking envelope in the top-right corner while a message is unread.
void drawEnvelope(Adafruit_GFX& canvas) {
  if (!inbox.unreadCount() || (millis() / 700) % 2) return;
  canvas.drawRect(112, 2, 14, 10, SH110X_WHITE);
  canvas.drawLine(112, 2, 119, 7, SH110X_WHITE);
  canvas.drawLine(125, 2, 119, 7, SH110X_WHITE);
}

// Vibration and LED pattern for a face. Emotions without a row in the table stay silent.
void playEmotionHaptic(Emotion e) {
  switch (e) {
    case Emotion::Happy:   led.play(Haptic::Happy); break;
    case Emotion::Excited: led.play(Haptic::Excited); break;
    case Emotion::Sad:     led.play(Haptic::Sad); break;
    case Emotion::Angry:   led.play(Haptic::Angry); break;
    case Emotion::Love:    led.play(Haptic::Heartbeat); break;
    case Emotion::Cuddle:  led.play(Haptic::Hug); break;
    case Emotion::Worried: led.play(Haptic::Shy); break;
    default: break;        // sleepy is left out on purpose: it would cut off the Goodnight pattern
  }
}

// Plays the patterns that belong to this bot's own face and to the partner coming online.
void updateHaptics() {
  static Emotion lastFace = Emotion::Neutral;
  static bool wasOnline = false;
  const Emotion now = face.lastingExpression();
  if (now != lastFace) {
    lastFace = now;
    playEmotionHaptic(now);
  }
  static bool wasConnected = false;
  const bool connected = mqtt.isConnected();
  if (connected && !wasConnected) led.play(Haptic::Connected);  // got online: three quick blinks
  wasConnected = connected;
  const bool online = paired() && mqtt.isPeerOnline();
  if (online && !wasOnline) led.play(Haptic::Online);
  wasOnline = online;
}

// Looks for a newer published firmware shortly after boot and then every few hours. Only while on Wi-Fi and
// not being set up over Bluetooth; the install itself runs in its own task and reboots the bot when done.
// Shows the outcome of a check started from the Settings menu (an install shows its own screen).
void showManualUpdateResult() {
  if (!manualUpdateCheck) return;
  const String r = ota.takeCheckResult();
  if (r.length() == 0) return;
  manualUpdateCheck = false;
  if (r == "uptodate") overlays.showCaption((String("Up to date ") + FIRMWARE_VERSION).c_str(), 4000);
  else if (r == "failed") overlays.showCaption("Update check failed", 4000);
}

void updateAutoUpdate() {
  showManualUpdateResult();
  static uint32_t nextCheck = FIRST_UPDATE_CHECK_MS;
  if (int32_t(millis() - nextCheck) < 0) return;
  if (!wifi.isConnected() || ota.isBusy() || ble.isCentralConnected() || menu.isOpen()) return;
  nextCheck = millis() + UPDATE_CHECK_MS;
  ota.checkForUpdate();
}

// Shown while the partner is online: three slanted blush lines on each cheek that fade in and out slowly.
void drawPartnerBlush(Adafruit_GFX& canvas) {
  const float t = float(millis() % 4000) / 4000.0f;
  const int lines = int((t < 0.5f ? t * 2.0f : (1.0f - t) * 2.0f) * 3.0f + 0.5f);  // 0..3..0
  for (int i = 0; i < lines; i++) {
    canvas.drawLine(19 + i * 6, 45, 23 + i * 6, 40, SH110X_WHITE);
    canvas.drawLine(93 + i * 6, 45, 97 + i * 6, 40, SH110X_WHITE);
  }
}

void updateLedMode() {
  // Just started: glow steadily until the bot is online (or 60 s pass, e.g. no Wi-Fi saved).
  const bool starting = !mqtt.isConnected() && millis() < STARTUP_GLOW_MS;
  led.setMode(starting ? LedMode::Starting
              : asleep ? LedMode::Asleep
              : (paired() && !mqtt.isPeerOnline()) ? LedMode::PartnerOffline
                                                    : LedMode::Heartbeat);
}

// A small dot at the top of the screen and a glance toward the sensor, on
// every touch action, menu open or not (item 7 of the feature list).
void drawTouchDot(Adafruit_GFX& canvas) {
  if (touchDotUntil == 0 || int32_t(millis() - touchDotUntil) >= 0) return;
  canvas.fillCircle(OLED_WIDTH / 2, 3, 2, SH110X_WHITE);
}

void handleTouch() {
  static const FaceAnimation::Step shortReaction[] = {
      {Emotion::Surprised, 500}, {Emotion::Happy, 3000}};
  static const FaceAnimation::Step longReaction[] = {
      {Emotion::Cuddle, 4500}, {Emotion::Happy, 1500}};

  const TouchEvent event = input.update();
  if (event == TouchEvent::Pressed) {
    wakeUp();
    touchDotUntil = millis() + TOUCH_DOT_MS;
    face.glanceToward(TOUCH_GAZE_X, TOUCH_GAZE_Y, TOUCH_GAZE_HOLD_MS);
    localTouched = true;
    localTouchAt = millis();
    if (paired()) mqtt.sendEvent("t");
    maybeTogether();
  }

  switch (event) {
    case TouchEvent::ShortTouch:
      if (menu.isOpen()) {
        menu.registerTap();
      } else if (linked()) {
        pendingLoveTaps++;
        loveTapDeadline = millis() + TOUCH_EMOTION_TAP_MS;
      } else {
        static uint32_t lastTapAt = 0;
        static uint8_t tapCount = 0;
        const uint32_t now = millis();
        tapCount = (lastTapAt && now - lastTapAt <= TOUCH_EMOTION_TAP_MS) ? tapCount + 1 : 1;
        lastTapAt = now;
        if (tapCount >= 3) {
          tapCount = 0;
          cycleEmotion();
        } else {
          Serial.println("[TOUCH] Short touch: surprised, then happy");
          face.playReaction(shortReaction, 2);
        }
      }
      break;
    case TouchEvent::LongTouch:
      if (menu.isOpen()) {
        menu.longSelect(settings);  // long touch = select inside Settings
      } else {
        pendingLoveTaps = 0;
        Serial.println("[TOUCH] Long touch: cuddle, then happy");
        face.playReaction(longReaction, 2);
        if (linked()) {
          mqtt.sendEvent("love:hug");
          overlays.showCaption("Sent: Hug", 2000);
        }
      }
      break;
    default:
      break;
  }
}

// A push button between PIN_MENU_BUTTON and 3V3 opens Settings, and closes it again.
void handleMenuButton() {
  static bool lastRaw = false, stable = false;
  static uint32_t changedAt = 0;
  const bool raw = digitalRead(PIN_MENU_BUTTON) == HIGH;
  const uint32_t now = millis();
  if (raw != lastRaw) {
    lastRaw = raw;
    changedAt = now;
  }
  if (raw != stable && now - changedAt >= MENU_BUTTON_DEBOUNCE_MS) {
    stable = raw;
    if (stable && !ota.isBusy()) {  // act on the press
      wakeUp();
      overlays.clearAll();
      menu.toggle();
      Serial.println(menu.isOpen() ? "[BUTTON] Settings open" : "[BUTTON] Settings closed");
    }
  }
}

void handlePeerEvents() {
  const String event = mqtt.takeInboundEvent();
  if (event.length() == 0) return;
  handleInboundEvent(event);
}

void handleSerial() {
  static String testLine;
  static bool lineMode = false;
  static bool setupLine = false;
  static bool sendLine = false;
  while (Serial.available()) {
    const char key = char(Serial.read());
    if (lineMode) {
      if (key == '\n' || key == '\r') {
        lineMode = false;
        if (sendLine) {  // ">love:heart": really send this event to the partner (test hook)
          sendLine = false;
          Serial.printf("[TEST] Sending to partner: %s\n", testLine.c_str());
          mqtt.sendEvent(testLine);
        } else if (setupLine) {  // "@dates 12-30 12-31 Name 330" or "@today 2026-12-30"
          setupLine = false;
          if (testLine.startsWith("dates ")) {
            char b[6], a[6], n[20] = "";
            int tz = 330;
            if (sscanf(testLine.c_str() + 6, "%5s %5s %19s %d", b, a, n, &tz) >= 2) {
              auto md = [](const char* s) { return uint16_t(atoi(s) * 100 + atoi(s + 3)); };
              special.set(strcmp(b, "-") ? md(b) : 0, strcmp(a, "-") ? md(a) : 0, n, tz);
              Serial.println("[TEST] Special days set");
            }
          } else if (testLine.startsWith("today ")) {
            int y, m, d;
            if (sscanf(testLine.c_str() + 6, "%d-%d-%d", &y, &m, &d) == 3) {
              special.useTestDate(y, m, d);
              Serial.println("[TEST] Pretending today is " + testLine.substring(6));
            }
          }
        } else if (testLine.length()) {
          Serial.printf("[TEST] Pretending the partner sent: %s\n", testLine.c_str());
          handleInboundEvent(testLine);
        }
        testLine = "";
      } else {
        testLine += key;
      }
      continue;
    }
    if (key == '>') {
      lineMode = true;
      sendLine = true;
      continue;
    }
    if (key == '!' || key == '@') {  // "!love:kiss", "!msg:hi", "!dance" / "@dates ...", "@today ..."
      lineMode = true;
      setupLine = key == '@';
      continue;
    }
    wakeUp();
    if (key >= '0' && key <= '9') {
      tourActive = false;
      stopDance();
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
  Serial.printf("[BOOT] Build %s\n", FIRMWARE_BUILD);

  // The LED starts first, so that it shows power even if something else fails.
  if (!led.begin()) Serial.println("[LED] PWM setup failed");
  input.begin();
  pinMode(PIN_MENU_BUTTON, INPUT_PULLDOWN);
  display.begin();
  face.begin();
  overlays.showFull(FullOverlay::Laddoo, 3000);  // welcome splash
  inbox.begin(settings);
  special.begin(settings);
  menu.attach(&inbox, &special);
  ble.begin(settings, wifi, ota, mqtt, special);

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
  handleMenuButton();
  menu.update(settings);
  menu.setPomodoroRunning(pomodoro.active());
  ble.setMessagesBlocked(pomodoro.active());
  if (pomodoro.update()) {  // the timer ran out
    overlays.showCaption("Pomodoro done!", 5000);
    led.play(Haptic::Happy);
    face.setExpression(Emotion::Happy);
    Serial.println("[POMO] Finished");
  }
  special.update(wifi.isConnected());
  handleSpecialDays();
  handleMenuCommand();
  updateLoveTaps();
  updateDance();
  updateLedMode();
  updateHaptics();
  updateAutoUpdate();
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
      if (overlays.fullActive() && !menu.isOpen()) {
        overlays.drawFull(display.canvas());
      } else if (menu.isOpen()) {
        menu.draw(display.canvas(), settings, wifi);
      } else if (ble.showSetupScreen()) {
        drawSetupScreen(display.canvas(), ble.statusForDisplay(), ble.lastPasskey());
      } else if (pomodoro.active()) {
        pomodoro.draw(display.canvas(), linked());
      } else {
        face.draw(display.canvas());
        if (linked() && !asleep) drawPartnerBlush(display.canvas());
      }
      if (overlays.captionActive() && !menu.isOpen()) overlays.drawCaption(display.canvas());
      if (!menu.isOpen() && !overlays.fullActive()) drawEnvelope(display.canvas());
      drawTouchDot(display.canvas());
    }
    display.endFrame();
  }

  // A board without an OLED (a headless test bot) is confirmed after 30 s of running instead.
  if (!bootConfirmed && (display.isOnline() || millis() > 30000)) {
    bootConfirmed = true;
    OtaManager::otaBootConfirmed();
    Serial.println("[OTA] Boot confirmed healthy");
  }

  printStatus();

  const uint32_t took = millis() - loopStart;
  if (took > longestLoopMs) longestLoopMs = took;
  delay(1);  // gives the ESP32 system tasks time to run
}
