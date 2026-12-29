// display_manager.h - OLED start-up, fault recovery and frame timing.
#pragma once
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Wire.h>
#include "config.h"

class DisplayManager {
 public:
  DisplayManager()
      : oled_(OLED_WIDTH, OLED_HEIGHT, &Wire, -1, OLED_I2C_HZ, OLED_I2C_HZ) {}

  void begin() {
    Wire.begin(PIN_OLED_SDA, PIN_OLED_SCL, OLED_I2C_HZ);
    scanBus();
    connect();
  }

  // Returns true when it is time to draw a new picture. The picture memory is
  // already cleared; draw on canvas(), then call endFrame().
  // If the OLED is missing or unplugged this returns false and looks for the
  // OLED again every 2 s, while the rest of the robot keeps working.
  bool beginFrame() {
    const uint32_t now = millis();
    if (!online_) {
      if (now - lastAttempt_ >= OLED_RETRY_MS) connect();
      return false;
    }
    if (now - lastFrame_ < OLED_FRAME_MS) return false;
    lastFrame_ = now;

    if (!responds(address_)) {
      online_ = false;
      lastAttempt_ = now;
      Serial.println("[OLED] Lost connection, will keep retrying");
      return false;
    }
    oled_.clearDisplay();
    return true;
  }

  // Sends the finished picture in one go, so half-drawn pictures never show.
  void endFrame() { oled_.display(); }

  Adafruit_GFX& canvas() { return oled_; }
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

  Adafruit_SSD1306 oled_;
  uint8_t address_ = 0;
  bool online_ = false;
  uint32_t lastAttempt_ = 0;
  uint32_t lastFrame_ = 0;
};
