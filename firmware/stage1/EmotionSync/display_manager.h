// display_manager.h - OLED start-up, fault recovery and the stage 1 test screen.
#pragma once
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Wire.h>
#include "config.h"

struct TestScreenData {
  bool touched;
  uint32_t shortTouches;
  uint32_t longTouches;
};

class DisplayManager {
 public:
  DisplayManager()
      : oled_(OLED_WIDTH, OLED_HEIGHT, &Wire, -1, OLED_I2C_HZ, OLED_I2C_HZ) {}

  void begin() {
    Wire.begin(PIN_OLED_SDA, PIN_OLED_SCL, OLED_I2C_HZ);
    scanBus();
    connect();
  }

  // Call on every loop() pass. If the OLED is missing or unplugged, the rest of
  // the robot keeps working and the OLED is looked for again every 2 s.
  void update(const TestScreenData& data) {
    const uint32_t now = millis();
    if (!online_) {
      if (now - lastAttempt_ >= OLED_RETRY_MS) connect();
      return;
    }
    if (now - lastFrame_ < OLED_FRAME_MS) return;
    lastFrame_ = now;

    if (!responds(address_)) {
      online_ = false;
      lastAttempt_ = now;
      Serial.println("[OLED] Lost connection, will keep retrying");
      return;
    }
    drawTestScreen(data);
    oled_.display();
  }

  bool isOnline() const { return online_; }

 private:
  static bool responds(uint8_t address) {
    Wire.beginTransmission(address);
    return Wire.endTransmission() == 0;
  }

  static void scanBus() {
    uint8_t found = 0;
    for (uint8_t address = 0x08; address < 0x78; address++) {
      if (responds(address)) {
        Serial.printf("[I2C] Device found at 0x%02X\n", address);
        found++;
      }
    }
    if (found == 0) Serial.println("[I2C] No device found, check VCC, GND, SDA, SCL");
  }

  void connect() {
    lastAttempt_ = millis();
    if (responds(0x3C)) address_ = 0x3C;
    else if (responds(0x3D)) address_ = 0x3D;
    else return;

    // Last argument false: Wire is already started on our own pins.
    if (!oled_.begin(SSD1306_SWITCHCAPVCC, address_, false, false)) {
      Serial.println("[OLED] Not enough memory for the frame buffer");
      return;
    }
    oled_.clearDisplay();
    oled_.display();
    online_ = true;
    Serial.printf("[OLED] Ready at 0x%02X\n", address_);
  }

  void drawTestScreen(const TestScreenData& data) {
    oled_.clearDisplay();
    oled_.setTextWrap(false);
    oled_.setTextSize(1);
    oled_.setTextColor(SSD1306_WHITE);

    // Outer frame: all four edges must be visible and straight.
    oled_.drawRect(0, 0, OLED_WIDTH, OLED_HEIGHT, SSD1306_WHITE);

    oled_.setCursor(7, 5);
    oled_.print("EmotionSync  Bot ");
    oled_.print(ROBOT_ID);

    oled_.setCursor(7, 20);
    oled_.print("Touch: ");
    oled_.print(data.touched ? "YES" : "no");
    if (data.touched) oled_.fillCircle(112, 24, 6, SSD1306_WHITE);
    else oled_.drawCircle(112, 24, 6, SSD1306_WHITE);

    oled_.setCursor(7, 33);
    oled_.print("Short:");
    oled_.print(data.shortTouches);
    oled_.setCursor(67, 33);
    oled_.print("Long:");
    oled_.print(data.longTouches);

    // Moving block: proves that nothing blocks the main loop.
    constexpr int16_t travel = OLED_WIDTH - 8 - 12;
    const int16_t step = (millis() / 20) % (2 * travel);
    const int16_t x = step < travel ? step : 2 * travel - step;
    oled_.fillRect(4 + x, 50, 12, 8, SSD1306_WHITE);
  }

  Adafruit_SSD1306 oled_;
  uint8_t address_ = 0;
  bool online_ = false;
  uint32_t lastAttempt_ = 0;
  uint32_t lastFrame_ = 0;
};
