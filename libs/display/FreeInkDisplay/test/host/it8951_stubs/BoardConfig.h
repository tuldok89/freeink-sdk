#pragma once

#include <cstdint>

namespace BoardConfig {
struct ActiveProfile {
  uint16_t displayWidth = 16;
  uint16_t displayHeight = 2;
  struct {
    int8_t sclk = 1;
    int8_t mosi = 2;
    int8_t cs = 3;
    int8_t busy = 4;
    int8_t powerEnable = -1;
  } display;
  struct {
    int8_t cs = 5;
  } sd;
};

inline ActiveProfile ACTIVE;
}  // namespace BoardConfig
