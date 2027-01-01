// settings_menu.h - the on-device Settings menu (item 5-6 of the feature
// list): opened/closed by a long touch hold (EmotionSync.ino sends that as
// MenuHold), navigated by tap count while held open:
//   1 tap  = move down     2 taps = move up     long touch = select
// A small arrow marks the selected item. Destructive actions (forgetting
// Wi-Fi, resetting the robot) go through a one-step Yes/Cancel confirm
// screen first, so a stray triple-tap can't trigger them by accident.
#pragma once
#include <Adafruit_GFX.h>
#include "config.h"
#include "settings_store.h"
#include "wifi_manager.h"
#include "inbox.h"
#include "special_days.h"

class SettingsMenu {
 public:
  void attach(Inbox* inbox, SpecialDays* special) {
    inbox_ = inbox;
    special_ = special;
  }

  bool isOpen() const { return screen_ != Screen::Closed; }

  // Lets the menu show "Stop Pomodoro" instead of "Pomodoro" while a timer runs.
  void setPomodoroRunning(bool running) { pomoRunning_ = running; }

  // Call once per MenuHold event. Opens if closed, closes if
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
    resolve(taps, settings, false);
  }

  // Call on a long touch while open: selects the highlighted item (or deletes the open message).
  void longSelect(SettingsStore& settings) {
    pendingTaps_ = 0;
    resolve(3, settings, true);
  }

  // A command for the main sketch ("mood:sad", "dance", "goodnight"), or ""
  // when there is none. The menu closes itself when it issues one.
  String takeCommand() {
    String c = command_;
    command_ = "";
    return c;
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
    } else if (screen_ == Screen::Mood) {
      drawList(canvas, kMoodLabels, kMoodItems);
    } else if (screen_ == Screen::Pomodoro) {
      drawList(canvas, kPomoLabels, kPomoItems);
    } else if (screen_ == Screen::Message) {
      drawMessage(canvas);
    } else {
      drawMain(canvas);
    }
  }

 private:
  enum class Screen : uint8_t { Closed, Main, Detail, Confirm, Mood, Message, Pomodoro };
  enum class Action : uint8_t { None, ForgetWifi, ResetRobot, StopPomo1, StopPomo2 };
  static constexpr uint8_t kMainItems = 13;
  static constexpr uint8_t kPomoItems = 4;
  static constexpr const char* kPomoLabels[kPomoItems] = {"15 minutes", "25 minutes", "50 minutes", "Back"};
  static constexpr uint8_t kPomoMinutes[3] = {15, 25, 50};
  static constexpr uint8_t kMoodItems = 6;
  static constexpr const char* kMainLabels[kMainItems] = {
      "Wi-Fi status", "ID & password", "Messages", "Special days", "Share mood",
      "Dance together", "Goodnight", "Pomodoro", "Update firmware", "Version", "Forget Wi-Fi", "Reset robot", "Exit"};
  static constexpr const char* kMoodLabels[kMoodItems] = {
      "Happy", "Sad", "Sleepy", "Busy", "Excited", "Back"};
  static constexpr const char* kMoodNames[kMoodItems - 1] = {
      "happy", "sad", "sleepy", "busy", "excited"};

  void resolve(uint8_t taps, SettingsStore& settings, bool isLong) {
    if (!isLong && taps > 2) return;  // only a long touch selects
    if (screen_ == Screen::Message) {
      resolveMessage(taps);
      return;
    }
    if (screen_ == Screen::Detail) {
      screen_ = Screen::Main;  // any tap group leaves a detail screen
      return;
    }
    const uint8_t count = screen_ == Screen::Confirm ? 2
                        : screen_ == Screen::Mood    ? kMoodItems
                        : screen_ == Screen::Pomodoro ? kPomoItems
                                                     : kMainItems;
    if (taps == 1) {
      selected_ = (selected_ + 1) % count;
    } else if (taps == 2) {
      selected_ = (selected_ + count - 1) % count;
    } else {
      activate(settings);
    }
  }

  void activate(SettingsStore& settings) {
    if (screen_ == Screen::Pomodoro) {
      if (selected_ < 3) {
        command_ = String("pomo:start:") + kPomoMinutes[selected_];
        screen_ = Screen::Closed;
      } else {
        screen_ = Screen::Main;
        selected_ = 7;
      }
      return;
    }
    if (screen_ == Screen::Confirm && pendingAction_ == Action::StopPomo1) {  // first question
      if (selected_ == 0) {
        pendingAction_ = Action::StopPomo2;
        selected_ = 1;  // Cancel is preselected again
      } else {
        pendingAction_ = Action::None;
        screen_ = Screen::Main;
        selected_ = 7;
      }
      return;
    }
    if (screen_ == Screen::Confirm && pendingAction_ == Action::StopPomo2) {  // second question
      if (selected_ == 0) {
        command_ = "pomo:stop";
        screen_ = Screen::Closed;
      } else {
        screen_ = Screen::Main;
        selected_ = 7;
      }
      pendingAction_ = Action::None;
      return;
    }
    if (screen_ == Screen::Mood) {
      if (selected_ < kMoodItems - 1) {
        command_ = String("mood:") + kMoodNames[selected_];
        screen_ = Screen::Closed;
      } else {
        screen_ = Screen::Main;
        selected_ = 4;
      }
      return;
    }
    if (screen_ == Screen::Confirm) {
      if (selected_ == 0 && pendingAction_ == Action::ForgetWifi) {
        settings.forgetAllWifi();
        command_ = "forgetwifi";  // the main sketch also drops the live connection
      }
      if (selected_ == 0 && pendingAction_ == Action::ResetRobot) {
        command_ = "resetrobot";  // the main sketch also forgets the Bluetooth pairings, then reboots
      }
      pendingAction_ = Action::None;
      screen_ = Screen::Main;
      selected_ = 0;
      return;
    }
    switch (selected_) {
      case 0: screen_ = Screen::Detail; detail_ = 0; break;  // Wi-Fi status
      case 1: screen_ = Screen::Detail; detail_ = 1; break;  // ID & password
      case 2: openMessages(); break;
      case 3: screen_ = Screen::Detail; detail_ = 3; break;  // Special days
      case 4: screen_ = Screen::Mood; selected_ = 0; break;  // Share mood
      case 5: command_ = "dance"; screen_ = Screen::Closed; break;
      case 6: command_ = "goodnight"; screen_ = Screen::Closed; break;
      case 7:                                                // Pomodoro / Stop Pomodoro
        if (pomoRunning_) {
          pendingAction_ = Action::StopPomo1;
          screen_ = Screen::Confirm;
          selected_ = 1;  // defaults to Cancel
        } else {
          screen_ = Screen::Pomodoro;
          selected_ = 1;  // 25 minutes
        }
        break;
      case 8: command_ = "update"; screen_ = Screen::Closed; break;          // Update firmware
      case 9: screen_ = Screen::Detail; detail_ = 4; break;                  // Version and build
      case 10:                                               // Forget Wi-Fi
        pendingAction_ = Action::ForgetWifi;
        screen_ = Screen::Confirm;
        selected_ = 1;  // defaults to Cancel
        break;
      case 11:                                               // Reset robot
        pendingAction_ = Action::ResetRobot;
        screen_ = Screen::Confirm;
        selected_ = 1;
        break;
      default: screen_ = Screen::Closed; break;               // Exit
    }
  }

  void drawMain(Adafruit_GFX& canvas) const {
    const char* labels[kMainItems];
    for (uint8_t i = 0; i < kMainItems; i++) labels[i] = kMainLabels[i];
    if (pomoRunning_) labels[7] = "Stop Pomodoro";
    if (inbox_ && inbox_->count()) {
      snprintf(messagesLabel_, sizeof(messagesLabel_), "Messages (%u)", inbox_->unreadCount() ? inbox_->unreadCount() : inbox_->count());
      labels[2] = messagesLabel_;
    }
    drawList(canvas, labels, kMainItems);
  }

  void openMessages() {
    if (!inbox_ || inbox_->count() == 0) {
      screen_ = Screen::Detail;
      detail_ = 2;
      return;
    }
    view_ = 0;
    for (int i = inbox_->count() - 1; i >= 0; i--) {  // oldest unread first
      if (inbox_->isUnread(i)) { view_ = i; break; }
    }
    inbox_->markRead(view_);
    screen_ = Screen::Message;
  }

  // 1 tap = next (after the last one: back), 2 taps = previous, 3 taps = delete.
  void resolveMessage(uint8_t taps) {
    if (!inbox_) { screen_ = Screen::Main; return; }
    if (taps == 1) {
      if (view_ + 1 < inbox_->count()) view_++;
      else { screen_ = Screen::Main; selected_ = 2; return; }
    } else if (taps == 2) {
      if (view_ > 0) view_--;
    } else {
      inbox_->remove(view_);
      if (inbox_->count() == 0) { screen_ = Screen::Main; selected_ = 2; return; }
      if (view_ >= inbox_->count()) view_ = inbox_->count() - 1;
    }
    inbox_->markRead(view_);
  }

  void drawMessage(Adafruit_GFX& canvas) const {
    if (!inbox_ || view_ >= inbox_->count()) return;
    canvas.setCursor(4, 13);
    canvas.printf("%u/%u 1:next 2:prev", view_ + 1, inbox_->count());
    const String& text = inbox_->at(view_);
    for (uint8_t line = 0; line < 4; line++) {
      const size_t from = size_t(line) * 20;
      if (from >= text.length()) break;
      canvas.setCursor(4, 24 + line * 9);
      canvas.print(text.substring(from, from + 20));
    }
  }

  // Five rows at a time; the window follows the selection.
  void drawList(Adafruit_GFX& canvas, const char* const* labels, uint8_t count) const {
    const uint8_t first = selected_ > 4 ? selected_ - 4 : 0;
    for (uint8_t row = 0; row < 5 && first + row < count; row++) {
      const uint8_t i = first + row;
      const int16_t y = 14 + row * 10;
      canvas.setCursor(16, y);
      canvas.print(labels[i]);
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
    } else if (detail_ == 1) {
      canvas.print("ID ");
      canvas.print(settings.robotId());
      canvas.setCursor(4, 30);
      canvas.print(settings.password());
    } else if (detail_ == 4) {
      canvas.print("Firmware ");
      canvas.print(FIRMWARE_VERSION);
      canvas.setCursor(4, 30);
      canvas.print("Build:");
      canvas.setCursor(4, 40);
      canvas.print(FIRMWARE_BUILD);
    } else if (detail_ == 2) {
      canvas.print("No messages yet");
    } else if (special_) {
      canvas.print("Birthday " + special_->countdown(special_->birthday()));
      canvas.setCursor(4, 29);
      canvas.print("Anniv. " + special_->countdown(special_->anniversary()));
      canvas.setCursor(4, 40);
      canvas.print(special_->birthday() || special_->anniversary() ? special_->name() : String("Set on the web page"));
    }
    canvas.setCursor(4, 56);
    canvas.print("Tap to go back");
  }

  void drawConfirm(Adafruit_GFX& canvas) const {
    const bool p1 = pendingAction_ == Action::StopPomo1, p2 = pendingAction_ == Action::StopPomo2;
    canvas.setCursor(4, 16);
    if (p1 || p2) {
      canvas.print(p1 ? "Are you sure to quit" : "Do you want to stop");
      canvas.setCursor(4, 26);
      canvas.print("Pomodoro?");
    } else {
      canvas.print(pendingAction_ == Action::ResetRobot ? "Reset robot?" : "Forget Wi-Fi?");
    }
    const char* options[2] = {p2 ? "Yes, stop" : "Yes", "Cancel"};
    for (uint8_t i = 0; i < 2; i++) {
      const int16_t y = ((p1 || p2) ? 38 : 32) + i * 12;
      canvas.setCursor(20, y);
      canvas.print(options[i]);
      if (selected_ == i) {
        canvas.setCursor(4, y);
        canvas.print(">");
      }
    }
  }

  bool pomoRunning_ = false;
  Screen screen_ = Screen::Closed;
  Action pendingAction_ = Action::None;
  Inbox* inbox_ = nullptr;
  SpecialDays* special_ = nullptr;
  mutable char messagesLabel_[20] = "";
  uint8_t view_ = 0;
  String command_;
  uint8_t selected_ = 0;
  uint8_t detail_ = 0;
  uint8_t pendingTaps_ = 0;
  uint32_t tapGroupDeadline_ = 0;
};
