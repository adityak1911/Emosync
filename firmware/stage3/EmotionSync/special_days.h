// special_days.h - Special Day Surprises: a birthday and an anniversary
// (month-day), a name, and the time zone, all set from the setup webpage.
// The clock comes from NTP once Wi-Fi is up (no battery clock on the ESP32).
// Each celebration, and the "tomorrow" reminder before it, fires once per
// year; what already fired is remembered in NVS.
#pragma once
#include <time.h>
#include "config.h"
#include "settings_store.h"

class SpecialDays {
 public:
  enum class Event : uint8_t { None, Birthday, Anniversary, BirthdayEve, AnniversaryEve };

  void begin(SettingsStore& settings) {
    settings_ = &settings;
    birthday_ = settings.getNum("spBday", 0);
    anniversary_ = settings.getNum("spAnn", 0);
    name_ = settings.getText("spName");
    tzMin_ = int16_t(int32_t(settings.getNum("spTz", 1440 + 330)) - 1440);  // default: India
  }

  void set(uint16_t birthday, uint16_t anniversary, const String& name, int16_t tzMin) {
    birthday_ = valid(birthday) ? birthday : 0;
    anniversary_ = valid(anniversary) ? anniversary : 0;
    name_ = name.substring(0, 16);
    tzMin_ = tzMin;
    settings_->putNum("spBday", birthday_);
    settings_->putNum("spAnn", anniversary_);
    settings_->putText("spName", name_);
    settings_->putNum("spTz", uint32_t(tzMin_ + 1440));
    ntpStarted_ = false;  // re-apply the time zone
  }

  uint16_t birthday() const { return birthday_; }
  uint16_t anniversary() const { return anniversary_; }
  const String& name() const { return name_; }

  String json() const {
    String j = "{\"birthday\":\"" + fmt(birthday_) + "\",\"anniversary\":\"" + fmt(anniversary_) + "\",";
    j += "\"name\":\"" + name_ + "\",\"tz\":\"" + String(tzMin_) + "\",";
    j += String("\"clock\":") + (clockValid() ? "true" : "false") + "}";
    return j;
  }

  // "Today!", "Tomorrow", "in 12 days", "not set" or "clock not set".
  String countdown(uint16_t mmdd) const {
    if (!mmdd) return "not set";
    int y, m, d;
    if (!today(y, m, d)) return "clock not set";
    const int n = daysUntil(mmdd, y, m, d);
    if (n == 0) return "Today!";
    if (n == 1) return "Tomorrow";
    return "in " + String(n) + " days";
  }

  // Call on every loop() pass; it only does real work every few seconds.
  void update(bool wifiUp) {
    if (wifiUp && !ntpStarted_) {
      configTime(long(tzMin_) * 60, 0, "pool.ntp.org", "time.google.com");
      ntpStarted_ = true;
      Serial.println("[TIME] Syncing the clock");
    }
    const uint32_t now = millis();
    if (now - lastCheck_ < 5000) return;
    lastCheck_ = now;
    int y, m, d;
    if (!today(y, m, d)) return;
    const uint32_t stamp = uint32_t(y) * 10000 + m * 100 + d;
    check(birthday_, stamp, "spDoneB", "spEveB", Event::Birthday, Event::BirthdayEve, y, m, d);
    check(anniversary_, stamp, "spDoneA", "spEveA", Event::Anniversary, Event::AnniversaryEve, y, m, d);
  }

  // The next celebration or reminder that is due, once.
  Event takeEvent() {
    for (Event e : {Event::Birthday, Event::Anniversary, Event::BirthdayEve, Event::AnniversaryEve}) {
      if (pending_[uint8_t(e)]) {
        pending_[uint8_t(e)] = false;
        return e;
      }
    }
    return Event::None;
  }

  void useTestDate(int y, int m, int d) { testY_ = y; testM_ = m; testD_ = d; }
  bool clockValid() const { int y, m, d; return today(y, m, d); }

 private:
  static bool valid(uint16_t v) { return v / 100 >= 1 && v / 100 <= 12 && v % 100 >= 1 && v % 100 <= 31; }
  static String fmt(uint16_t v) {
    if (!v) return "";
    char b[8];
    snprintf(b, sizeof(b), "%02u-%02u", v / 100, v % 100);
    return b;
  }

  bool today(int& y, int& m, int& d) const {
    if (testY_) { y = testY_; m = testM_; d = testD_; return true; }
    const time_t t = time(nullptr);
    if (t < 1700000000) return false;
    struct tm lt;
    localtime_r(&t, &lt);
    y = lt.tm_year + 1900;
    m = lt.tm_mon + 1;
    d = lt.tm_mday;
    return true;
  }

  static int daysUntil(uint16_t mmdd, int y, int m, int d) {
    struct tm a = {};
    a.tm_year = y - 1900; a.tm_mon = m - 1; a.tm_mday = d; a.tm_hour = 12;
    const time_t t0 = mktime(&a);
    struct tm b = {};
    b.tm_year = y - 1900; b.tm_mon = mmdd / 100 - 1; b.tm_mday = mmdd % 100; b.tm_hour = 12;
    time_t t1 = mktime(&b);
    if (t1 < t0) {
      struct tm c = {};
      c.tm_year = y - 1900 + 1; c.tm_mon = mmdd / 100 - 1; c.tm_mday = mmdd % 100; c.tm_hour = 12;
      t1 = mktime(&c);
    }
    return int((t1 - t0 + 43200) / 86400);
  }

  void check(uint16_t mmdd, uint32_t stamp, const char* doneKey, const char* eveKey,
             Event on, Event eve, int y, int m, int d) {
    if (!mmdd) return;
    const int n = daysUntil(mmdd, y, m, d);
    if (n == 0 && settings_->getNum(doneKey) != stamp) {
      settings_->putNum(doneKey, stamp);
      pending_[uint8_t(on)] = true;
    } else if (n == 1 && settings_->getNum(eveKey) != stamp) {
      settings_->putNum(eveKey, stamp);
      pending_[uint8_t(eve)] = true;
    }
  }

  SettingsStore* settings_ = nullptr;
  uint16_t birthday_ = 0;
  uint16_t anniversary_ = 0;
  String name_;
  int16_t tzMin_ = 330;
  bool ntpStarted_ = false;
  uint32_t lastCheck_ = 0;
  bool pending_[5] = {false, false, false, false, false};
  int testY_ = 0, testM_ = 0, testD_ = 0;
};
