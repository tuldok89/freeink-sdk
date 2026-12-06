#pragma once

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#define HIGH 1
#define LOW 0
#define INPUT 0
#define OUTPUT 1

struct FakeSerial {
  bool enabled = false;
  std::vector<std::string> lines;

  explicit operator bool() const { return enabled; }

  void printf(const char* text) {
    if (enabled && text) lines.emplace_back(text);
  }

  template <class T, class... Rest>
  void printf(const char* fmt, T first, Rest... rest) {
    if (!enabled || !fmt) return;
    char buf[256];
    std::snprintf(buf, sizeof(buf), fmt, first, rest...);
    lines.emplace_back(buf);
  }

  void clear() { lines.clear(); }
};

inline FakeSerial Serial;

inline unsigned long millis() {
  static unsigned long now = 0;
  return ++now;
}
inline void delay(unsigned long) {}
inline int digitalRead(int) { return HIGH; }
inline void digitalWrite(int, int) {}
inline void pinMode(int, int) {}
