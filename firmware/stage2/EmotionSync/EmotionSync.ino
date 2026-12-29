// EmotionSync - Stage 2: animated face with touch reactions.
//
// Board:     "DOIT ESP32 DEVKIT V1" (esp32 by Espressif Systems, 3.x or 4.x)
// Libraries: Adafruit SSD1306, Adafruit GFX Library, Adafruit BusIO
//
// Nothing in loop() waits: every module checks the clock and returns.
//
// Serial Monitor commands (115200 baud):
//   0-9  show one expression until you choose another
//   t    tour: show all ten expressions, 3 s each
//   b    blink now

#include "config.h"
#include "display_manager.h"
#include "emotion_types.h"
#include "face_animation.h"
#include "input_manager.h"
#include "led_manager.h"

#if ESP_ARDUINO_VERSION_MAJOR < 3
#error "Please update 'esp32 by Espressif Systems' to 3.x or newer in Boards Manager."
#endif

constexpr uint32_t TOUR_STEP_MS = 3000;

DisplayManager display;
FaceAnimation face;
InputManager input;
LedManager led;

bool tourActive = false;
uint8_t tourIndex = 0;
uint32_t tourStepStart = 0;
uint32_t longestLoopMs = 0;
uint32_t lastStatusPrint = 0;

void showLasting(Emotion emotion) {
  face.setExpression(emotion);
  Serial.printf("[FACE] %s\n", emotionName(emotion));
}

void handleTouch() {
  static const FaceAnimation::Step shortReaction[] = {
      {Emotion::Surprised, 500}, {Emotion::Happy, 3000}};
  static const FaceAnimation::Step longReaction[] = {
      {Emotion::Love, 4000}, {Emotion::Happy, 1500}};

  switch (input.update()) {
    case TouchEvent::ShortTouch:
      Serial.println("[TOUCH] Short touch: surprised, then happy");
      face.playReaction(shortReaction, 2);
      break;
    case TouchEvent::LongTouch:
      Serial.println("[TOUCH] Long touch: love, then happy");
      face.playReaction(longReaction, 2);
      break;
    default:
      break;
  }
}

void handleSerial() {
  if (!Serial.available()) return;
  const char key = char(Serial.read());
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

void printStatus() {
  const uint32_t now = millis();
  if (now - lastStatusPrint < STATUS_PRINT_MS) return;
  lastStatusPrint = now;
  Serial.printf("[STATUS] up %lu s | OLED %s | touch %s | face %s | free heap %lu | longest loop %lu ms\n",
                (unsigned long)(now / 1000), display.isOnline() ? "ok" : "MISSING",
                input.isReady() ? "ready" : "WAITING", emotionName(face.shownExpression()),
                (unsigned long)ESP.getFreeHeap(), (unsigned long)longestLoopMs);
  longestLoopMs = 0;
}

void setup() {
  Serial.begin(SERIAL_BAUD);
  Serial.printf("\n[BOOT] EmotionSync stage 2, robot %c, ESP32 core %s\n",
                ROBOT_ID, ESP_ARDUINO_VERSION_STR);

  // The LED starts first, so that it shows power even if something else fails.
  if (!led.begin()) Serial.println("[LED] PWM setup failed");
  input.begin();
  display.begin();
  face.begin();
  Serial.println("[HELP] Type 0-9 for one expression, t for a tour, b for a blink");
}

void loop() {
  const uint32_t loopStart = millis();

  led.update();
  handleTouch();
  handleSerial();
  updateTour();
  face.updateFaceAnimation();
  if (display.beginFrame()) {
    face.draw(display.canvas());
    display.endFrame();
  }
  printStatus();

  const uint32_t took = millis() - loopStart;
  if (took > longestLoopMs) longestLoopMs = took;
  delay(1);  // gives the ESP32 system tasks time to run
}
