#pragma once

#include <cstdlib>

constexpr int MALLOC_CAP_SPIRAM = 1;
inline int heapCapsAllocationCount = 0;
inline int heapCapsFailAt = -1;
inline void* heap_caps_malloc(size_t size, int) {
  if (++heapCapsAllocationCount == heapCapsFailAt) return nullptr;
  return std::malloc(size);
}
