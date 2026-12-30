// emotion_types.h - the ten emotions, shared by every module.
#pragma once
#include <Arduino.h>

enum class Emotion : uint8_t {
  Neutral, Happy, Sad, Angry, Surprised, Excited, Sleepy, Curious, Worried, Love, Cuddle
};
constexpr uint8_t EMOTION_COUNT = 11;

inline const char* emotionName(Emotion emotion) {
  static const char* const names[EMOTION_COUNT] = {
      "neutral", "happy", "sad", "angry", "surprised",
      "excited", "sleepy", "curious", "worried", "love", "cuddle"};
  const uint8_t index = uint8_t(emotion);
  return index < EMOTION_COUNT ? names[index] : "unknown";
}

struct MoodInfo {
  const char* name;
  Emotion own;    // the face shown on the bot that chose the mood
  Emotion reply;  // how the partner reacts, never a copy sent on again
};
inline const MoodInfo MOODS[] = {
    {"happy", Emotion::Happy, Emotion::Happy},       {"sad", Emotion::Sad, Emotion::Worried},
    {"sleepy", Emotion::Sleepy, Emotion::Sleepy},    {"busy", Emotion::Curious, Emotion::Curious},
    {"excited", Emotion::Excited, Emotion::Excited}};

