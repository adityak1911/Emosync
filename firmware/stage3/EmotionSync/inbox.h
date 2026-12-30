// inbox.h - Secret Message Inbox: up to INBOX_MAX short messages from the
// partner, kept in NVS until the user deletes them. Index 0 is the newest.
// A message stays "unread" (the envelope blinks on the face) until it is
// opened from Settings > Messages.
#pragma once
#include "config.h"
#include "settings_store.h"

class Inbox {
 public:
  void begin(SettingsStore& settings) {
    settings_ = &settings;
    for (uint8_t i = 0; i < INBOX_MAX; i++) msgs_[i] = settings.getText(key(i).c_str());
    unread_ = settings.getNum("inbUnread", 0) & mask();
  }

  // ASCII only, no quote or backslash (they would break the message JSON),
  // trimmed to MESSAGE_MAX_LEN.
  static String clean(const String& in) {
    String out;
    for (size_t i = 0; i < in.length() && out.length() < MESSAGE_MAX_LEN; i++) {
      const char c = in[i];
      if (c >= 32 && c <= 126 && c != '"' && c != '\\') out += c;
      else if (c < 0 || c > 126) out += '?';
    }
    out.trim();
    return out;
  }

  void add(const String& text) {
    const String t = clean(text);
    if (!t.length()) return;
    for (int i = INBOX_MAX - 1; i > 0; i--) msgs_[i] = msgs_[i - 1];
    msgs_[0] = t;
    unread_ = ((unread_ << 1) | 1) & mask();
    save();
  }

  uint8_t count() const {
    uint8_t n = 0;
    while (n < INBOX_MAX && msgs_[n].length()) n++;
    return n;
  }
  uint8_t unreadCount() const {
    uint8_t n = 0;
    for (uint8_t i = 0; i < INBOX_MAX; i++) if (msgs_[i].length() && (unread_ >> i & 1)) n++;
    return n;
  }
  const String& at(uint8_t i) const { return msgs_[i]; }
  bool isUnread(uint8_t i) const { return unread_ >> i & 1; }

  void markRead(uint8_t i) {
    if (!isUnread(i)) return;
    unread_ &= ~(1u << i);
    settings_->putNum("inbUnread", unread_);
  }

  void remove(uint8_t i) {
    if (i >= INBOX_MAX) return;
    for (uint8_t k = i; k + 1 < INBOX_MAX; k++) msgs_[k] = msgs_[k + 1];
    msgs_[INBOX_MAX - 1] = "";
    const uint32_t low = unread_ & ((1u << i) - 1);
    const uint32_t high = (unread_ >> (i + 1)) << i;
    unread_ = (low | high) & mask();
    save();
  }

 private:
  static uint32_t mask() { return (1u << INBOX_MAX) - 1; }
  static String key(uint8_t i) { return String("inb") + i; }
  void save() {
    for (uint8_t i = 0; i < INBOX_MAX; i++) settings_->putText(key(i).c_str(), msgs_[i]);
    settings_->putNum("inbUnread", unread_);
  }

  SettingsStore* settings_ = nullptr;
  String msgs_[INBOX_MAX];
  uint32_t unread_ = 0;
};
