// EmotionSync - Stage 1: ESP32 + OLED + TTP223 + LED prototype.
//
// Board:     "DOIT ESP32 DEVKIT V1" (esp32 by Espressif Systems, 3.x or 4.x)
// Libraries: Adafruit SSD1306, Adafruit GFX Library, Adafruit BusIO
//
// Nothing in loop() waits: every module checks the clock and returns.

#include "config.h"
#include "display_manager.h"
#include "input_manager.h"
#include "led_manager.h"

#if ESP_ARDUINO_VERSION_MAJOR < 3
#error "Please update 'esp32 by Espressif Systems' to 3.x or newer in Boards Manager."
#endif

DisplayManager display;
InputManager input;
LedManager led;

uint32_t shortTouches = 0;
uint32_t longTouches = 0;
uint32_t longestLoopMs = 0;
uint32_t lastStatusPrint = 0;

void handleTouch() {
  switch (input.update()) {
    case TouchEvent::Pressed:
      Serial.println("[TOUCH] Pressed");
      break;
    case TouchEvent::ShortTouch:
      shortTouches++;
      Serial.printf("[TOUCH] Short touch, total %lu\n", (unsigned long)shortTouches);
      break;
    case TouchEvent::LongTouch:
      longTouches++;
      Serial.printf("[TOUCH] Long touch, total %lu\n", (unsigned long)longTouches);
      break;
    case TouchEvent::None:
      break;
  }
}

void printStatus() {
  const uint32_t now = millis();
  if (now - lastStatusPrint < STATUS_PRINT_MS) return;
  lastStatusPrint = now;
  Serial.printf("[STATUS] up %lu s | OLED %s | touch %s | free heap %lu | longest loop %lu ms\n",
                (unsigned long)(now / 1000), display.isOnline() ? "ok" : "MISSING",
                input.isReady() ? "ready" : "WAITING",
                (unsigned long)ESP.getFreeHeap(), (unsigned long)longestLoopMs);
  longestLoopMs = 0;
}

void setup() {
  Serial.begin(SERIAL_BAUD);
  Serial.printf("\n[BOOT] EmotionSync stage 1, robot %c, ESP32 core %s\n",
                ROBOT_ID, ESP_ARDUINO_VERSION_STR);

  // The LED starts first, so that it shows power even if something else fails.
  if (!led.begin()) Serial.println("[LED] PWM setup failed");
  input.begin();
  display.begin();
}

void loop() {
  const uint32_t loopStart = millis();

  led.update();
  handleTouch();
  display.update({input.isTouched(), shortTouches, longTouches});
  printStatus();

  const uint32_t took = millis() - loopStart;
  if (took > longestLoopMs) longestLoopMs = took;
  delay(1);  // gives the ESP32 system tasks time to run
}
