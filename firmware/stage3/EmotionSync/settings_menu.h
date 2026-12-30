// settings_menu.h - the on-device Settings menu (item 5-6 of the feature
// list): opened/closed by a 10 s touch hold (EmotionSync.ino sends that as
// MenuHold), navigated by tap count while held open:
//   1 tap  = move down     2 taps = move up     3+ taps = select/toggle
// A small arrow marks the selected item. Destructive actions (forgetting
// Wi-Fi, resetting the robot) go through a one-step Yes/Cancel confirm
// screen first, so a stray triple-tap can't trigger them by accident.
#pragma once
#include <Adafruit_GFX.h>
#include "config.h"
#include "settings_store.h"
#include "wifi_manager.h"

class SettingsMenu {
 public:
  bool isOpen() const { return screen_ != Screen::Closed; }

  // Call once per MenuHold event (a 10 s hold). Opens if closed, closes if
  // already open, which is what "hold 10 s again to close" needs.
  void toggle() {
    if (screen_ == Screen::Closed) {
      screen_ = Screen::Main;
      selected_ = 0;
      pendingTaps_ = 0;
    } else {
      screen_ = Screen::Closed;
    }
  }

  // Call once per ShortTouch while isOpen(). Buffers taps into a group;
  // the group is only acted on once it goes quiet (see update()), so a
  // double or triple tap isn't read as two or three separate single taps.
  void registerTap() {
    pendingTaps_++;
    tapGroupDeadline_ = millis() + TOUCH_TAP_GROUP_MS;
  }

  // Call on every loop() pass regardless of touch state.
  void update(SettingsStore& settings) {
    if (pendingTaps_ == 0) return;
    if (int32_t(millis() - tapGroupDeadline_) < 0) return;
    const uint8_t taps = pendingTaps_;
    pendingTaps_ = 0;
    resolve(taps, settings);
  }

  void draw(Adafruit_GFX& canvas, SettingsStore& settings, WifiManager& wifi) const {
    canvas.setTextWrap(false);
    canvas.setTextSize(1);
    canvas.setTextColor(SH110X_WHITE);
    canvas.drawRect(0, 0, OLED_WIDTH, OLED_HEIGHT, SH110X_WHITE);
    canvas.setCursor(34, 4);
    canvas.print("Settings");

    if (screen_ == Screen::Detail) {
      drawDetail(canvas, settings, wifi);
    } else if (screen_ == Screen::Confirm) {
      drawConfirm(canvas);
    } else {
      drawMain(canvas);
    }
  }

 private:
  enum class Screen : uint8_t { Closed, Main, Detail, Confirm };
  enum class Action : uint8_t { None, ForgetWifi, ResetRobot };
  static constexpr uint8_t kMainItems = 5;

  void resolve(uint8_t taps, SettingsStore& settings) {
    if (screen_ == Screen::Detail) {
      screen_ = Screen::Main;  // any tap group leaves a detail screen
      return;
    }
    const uint8_t count = (screen_ == Screen::Confirm) ? 2 : kMainItems;
    if (taps == 1) {
      selected_ = (selected_ + 1) % count;
    } else if (taps == 2) {
      selected_ = (selected_ + count - 1) % count;
    } else {
      activate(settings);
    }
  }

  void activate(SettingsStore& settings) {
    if (screen_ == Screen::Confirm) {
      if (selected_ == 0 && pendingAction_ == Action::ForgetWifi) settings.forgetAllWifi();
      if (selected_ == 0 && pendingAction_ == Action::ResetRobot) {
        settings.resetAll();
        ESP.restart();
      }
      pendingAction_ = Action::None;
      screen_ = Screen::Main;
      selected_ = 0;
      return;
    }
    switch (selected_) {
      case 0: screen_ = Screen::Detail; detail_ = 0; break;  // Wi-Fi status
      case 1: screen_ = Screen::Detail; detail_ = 1; break;  // ID & password
      case 2:                                                // Forget Wi-Fi
        pendingAction_ = Action::ForgetWifi;
        screen_ = Screen::Confirm;
        selected_ = 1;  // defaults to Cancel
        break;
      case 3:                                                // Reset robot
        pendingAction_ = Action::ResetRobot;
        screen_ = Screen::Confirm;
        selected_ = 1;
        break;
      default: screen_ = Screen::Closed; break;               // Exit
    }
  }

  void drawMain(Adafruit_GFX& canvas) const {
    static const char* items[kMainItems] = {"Wi-Fi status", "ID & password", "Forget Wi-Fi",
                                             "Reset robot", "Exit"};
    for (uint8_t i = 0; i < kMainItems; i++) {
      const int16_t y = 14 + i * 10;
      canvas.setCursor(16, y);
      canvas.print(items[i]);
      if (selected_ == i) {
        canvas.setCursor(4, y);
        canvas.print(">");
      }
    }
  }

  void drawDetail(Adafruit_GFX& canvas, SettingsStore& settings, WifiManager& wifi) const {
    canvas.setCursor(4, 18);
    if (detail_ == 0) {
      canvas.print(wifi.isConnected() ? "Connected" : "Not connected");
      canvas.setCursor(4, 30);
      canvas.print(wifi.ssid());
      canvas.setCursor(4, 42);
      canvas.print(wifi.isConnected() ? WiFi.localIP().toString() : "");
    } else {
      canvas.print("ID ");
      canvas.print(settings.robotId());
      canvas.setCursor(4, 30);
      canvas.print(settings.password());
    }
    canvas.setCursor(4, 56);
    canvas.print("Tap to go back");
  }

  void drawConfirm(Adafruit_GFX& canvas) const {
    canvas.setCursor(4, 16);
    canvas.print(pendingAction_ == Action::ResetRobot ? "Reset robot?" : "Forget Wi-Fi?");
    static const char* options[2] = {"Yes", "Cancel"};
    for (uint8_t i = 0; i < 2; i++) {
      const int16_t y = 32 + i * 12;
      canvas.setCursor(20, y);
      canvas.print(options[i]);
      if (selected_ == i) {
        canvas.setCursor(4, y);
        canvas.print(">");
      }
    }
  }

  Screen screen_ = Screen::Closed;
  Action pendingAction_ = Action::None;
  uint8_t selected_ = 0;
  uint8_t detail_ = 0;
  uint8_t pendingTaps_ = 0;
  uint32_t tapGroupDeadline_ = 0;
};
