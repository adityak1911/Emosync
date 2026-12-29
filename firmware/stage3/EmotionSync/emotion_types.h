// emotion_types.h - the ten emotions, shared by every module.
#pragma once
#include <Arduino.h>

enum class Emotion : uint8_t {
  Neutral, Happy, Sad, Angry, Surprised, Excited, Sleepy, Curious, Worried, Love
};
constexpr uint8_t EMOTION_COUNT = 10;

inline const char* emotionName(Emotion emotion) {
  static const char* const names[EMOTION_COUNT] = {
      "neutral", "happy", "sad", "angry", "surprised",
      "excited", "sleepy", "curious", "worried", "love"};
  const uint8_t index = uint8_t(emotion);
  return index < EMOTION_COUNT ? names[index] : "unknown";
}
