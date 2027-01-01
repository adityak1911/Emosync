// led_manager.h - non-blocking heartbeat ("lub-dub") on an ordinary LED.
#pragma once
#include <math.h>
#include "config.h"

enum class LedMode : uint8_t { Heartbeat, PartnerOffline, Asleep, Starting };

// One channel of a pattern: "on" ms on, "off" ms off, repeated "rep" times (off = 0 for a single long pulse).
struct HapticSeg { uint16_t on; uint16_t off; uint8_t rep; };
struct HapticPattern { HapticSeg vib; HapticSeg led; };
enum class Haptic : uint8_t { Happy, Excited, Kiss, Hug, Shy, Missing, Heartbeat, LoveReceived, Sad, Angry, Sleepy,
                              Goodnight, Online, NewMessage, Connected };

// Vibration and LED patterns for each emotion or event (the table in the project notes).
inline HapticPattern hapticPattern(Haptic h) {
  switch (h) {
    case Haptic::Happy:        return {{100, 100, 3},  {300, 200, 2}};
    case Haptic::Excited:      return {{250, 100, 3},  {100, 100, 5}};
    case Haptic::Kiss:         return {{70, 100, 2},   {50, 100, 2}};
    case Haptic::Hug:          return {{700, 0, 1},    {1000, 300, 1}};
    case Haptic::Shy:          return {{50, 500, 2},   {100, 500, 2}};
    case Haptic::Missing:      return {{100, 2000, 1}, {1500, 1000, 1}};
    case Haptic::Heartbeat:    return {{80, 120, 2},   {100, 120, 2}};
    case Haptic::LoveReceived: return {{120, 100, 3},  {150, 150, 3}};
    case Haptic::Sad:          return {{80, 1500, 1},  {1500, 1000, 1}};
    case Haptic::Angry:        return {{300, 100, 2},  {50, 50, 6}};
    case Haptic::Sleepy:       return {{50, 3000, 1},  {2000, 2000, 1}};
    case Haptic::Goodnight:    return {{100, 500, 1},  {3000, 2000, 1}};
    case Haptic::Online:       return {{0, 0, 0},      {3000, 0, 1}};  // no vibration, LED steady on
    case Haptic::NewMessage:   return {{60, 100, 2},   {150, 150, 2}};
    case Haptic::Connected:    return {{0, 0, 0},      {120, 120, 3}};  // three quick blinks: the bot just got online
  }
  return {{0, 0, 0}, {0, 0, 0}};
}

class LedManager {
 public:
  void setMode(LedMode mode) { mode_ = mode; }

  bool begin() {
    pinMode(PIN_VIBRATION, OUTPUT);
    digitalWrite(PIN_VIBRATION, LOW);
    ok_ = ledcAttach(PIN_LED, LED_PWM_HZ, LED_PWM_BITS);
    return ok_;
  }

  // Starts a pattern now, replacing any pattern still playing. The normal heartbeat resumes afterwards.
  void play(Haptic h) {
    pattern_ = hapticPattern(h);
    patternStart_ = millis();
    playing_ = true;
  }

  // Call on every loop() pass. Depends only on the clock, never on the
  // display, the touch sensor or the network.
  void update() {
    const uint32_t now = millis();
    if (!ok_ || now - lastUpdate_ < 10) return;
    lastUpdate_ = now;

    if (playing_) {
      const uint32_t t = now - patternStart_;
      const bool vibOn = channelOn(pattern_.vib, t), ledOn = channelOn(pattern_.led, t);
      digitalWrite(PIN_VIBRATION, vibOn ? HIGH : LOW);
      ledcWrite(PIN_LED, ledOn ? ((1UL << LED_PWM_BITS) - 1) : 0);
      if (t >= channelLength(pattern_.vib) && t >= channelLength(pattern_.led)) {
        playing_ = false;
        digitalWrite(PIN_VIBRATION, LOW);
      }
      return;
    }

    float level;
    if (mode_ == LedMode::Starting) {
      level = LED_MAX_LEVEL;  // steady glow while the bot is starting up and connecting
    } else if (mode_ == LedMode::Asleep) {
      level = LED_ASLEEP_LEVEL;
    } else if (mode_ == LedMode::PartnerOffline) {
      // A slow, faint breath: the heart fades because the partner is away.
      const float s = 0.5f + 0.5f * sinf(float(now % LED_OFFLINE_PERIOD_MS) * 6.2832f / LED_OFFLINE_PERIOD_MS);
      level = LED_ASLEEP_LEVEL + (LED_OFFLINE_MAX_LEVEL - LED_ASLEEP_LEVEL) * s;
    } else {
      const float t = float(now % LED_BEAT_PERIOD_MS);
      const float beat = pulse(t, 150.0f, 70.0f) + 0.6f * pulse(t, 420.0f, 90.0f);
      level = LED_MIN_LEVEL + (LED_MAX_LEVEL - LED_MIN_LEVEL) * fminf(beat, 1.0f);
    }

    // Squaring makes the fade look even to the eye.
    const uint32_t maxDuty = (1UL << LED_PWM_BITS) - 1;
    ledcWrite(PIN_LED, uint32_t(level * level * maxDuty));
  }

 private:
  static uint32_t channelLength(const HapticSeg& s) { return uint32_t(s.on + s.off) * s.rep; }
  static bool channelOn(const HapticSeg& s, uint32_t t) {
    if (!s.rep || t >= channelLength(s)) return false;
    return (t % (s.on + s.off)) < s.on;
  }

  // Smooth bump of height 1 centred on `centre` ms.
  static float pulse(float t, float centre, float width) {
    const float x = (t - centre) / width;
    return expf(-x * x);
  }

  LedMode mode_ = LedMode::Heartbeat;
  bool ok_ = false;
  uint32_t lastUpdate_ = 0;
  HapticPattern pattern_ = {{0, 0, 0}, {0, 0, 0}};
  uint32_t patternStart_ = 0;
  bool playing_ = false;
};
