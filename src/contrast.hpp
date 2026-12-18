#pragma once
#include <algorithm>
#include <cstdint>

// Apply once at load time to opaque RGB artwork in a 32-bit pixel buffer.
inline void adjustContrast(unsigned char *data, int width, int height,
                           int stride, int percent) {
  uint8_t levels[256];
  for (int i = 0; i < 256; ++i)
    levels[i] = std::clamp(128 + (i - 128) * percent / 100, 0, 255);
  for (int y = 0; y < height; ++y) {
    auto pixel = data + y * stride;
    for (int x = 0; x < width; ++x, pixel += 4)
      for (int i = 0; i < 3; ++i)
        pixel[i] = levels[pixel[i]];
  }
}
