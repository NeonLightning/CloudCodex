#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace acid {
// Both renderers use the same packed RGB pixels. Only the rim gets shaded.
constexpr int side = 31, cap = 13;
struct Stop {
  double at;
  unsigned rgb;
};
inline unsigned mix(unsigned a, unsigned b, double t) {
  unsigned out = 0;
  for (int shift : {0, 8, 16}) {
    int u = (a >> shift) & 255, v = (b >> shift) & 255;
    out |= unsigned(u + (v - u) * t + .5) << shift;
  }
  return out;
}

// Bayer thresholds are anchored to the frame so redraws never shimmer.
inline double threshold(int x, int y) {
  constexpr int rank[4][4] = {
      {0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
  return (rank[y & 3][x & 3] + .5) / 16.;
}
inline unsigned metal(double x, double y, double d) {
  // Warp the reflected bands into folds instead of a straight gradient.
  double f = x * .83 + y * .76 + .065 * std::sin(y * 13 + x * 7) +
             .035 * std::sin(23 * x - 6 * y);
  f = std::abs(std::remainder(f * 2.45, 2.));
  constexpr Stop stops[] = {{0, 0x191613},   {.085, 0x493c28}, {.20, 0xb19954},
                            {.34, 0x9c8042}, {.48, 0xaaa0a0},  {.72, 0xb9b2c9},
                            {.84, 0x978e95}, {.95, 0x4d402e},  {1, 0x191613}};
  for (int i = 1; i < int(sizeof(stops) / sizeof(stops[0])); ++i) {
    auto a = stops[i - 1], b = stops[i];
    if (f <= b.at) {
      double t = (f - a.at) / (b.at - a.at);
      return mix(a.rgb, b.rgb, std::floor(t * 2 + d) * .5);
    }
  }
  return stops[0].rgb;
}

enum class Part { Terminal, Toolbar, Sidebar };
constexpr int railWidth = 12;
struct Frame {
  const Part part;
  explicit Frame(Part part = Part::Terminal) : part(part) {}
  int width = 0, height = 0;
  std::vector<uint32_t> pixels;
  void render(int w, int h) {
    if (w <= 0 || h <= 0 || (w == width && h == height))
      return;
    width = w;
    height = h;
    pixels.resize(size_t(w) * h);
    bool toolbar = part == Part::Toolbar, rail = part == Part::Sidebar;
    int inset = rail ? 5 : cap;
    double cycles =
        std::max(1., std::round((h - 2 * inset) / (rail ? 8. : 11.)));
    for (int y = 0; y < h; ++y) {
      int v = std::min(y, h - 1 - y);
      // Fit full teeth between the corners, with small horizontal barbs.

      double phase =
          std::abs(std::remainder(
              (v - inset + .5) * cycles / std::max(1, h - 2 * inset), 1.)) *
          2;
      double tooth = phase * 16;
      for (int x = 0; x < w; ++x) {
        int u = std::min(x, w - 1 - x);
        if (part == Part::Terminal && v >= cap && u >= side) {
          x = w - side - 1;
          continue;
        }
        double d = threshold(x, y);
        unsigned rgb =
            metal(double(x) / w, toolbar ? .14 * y / h : double(y) / h, d);
        double rim = u - std::max(0, cap - v) * .85;
        unsigned blue = mix(
            0x101f57, 0x264caf,
            std::floor((.5 + .4 * std::sin(y * .041 + x * .011)) * 3 + d) / 3);
        if (toolbar) {
          if (u < w * .13 + (h - y) * 2 + 45 * (d - .5))
            rgb = blue;
          if (v == 6 && u < w * .33 && x % 9 < 2)
            rgb = 0x252139;
        } else if (rail) {
          if (u < 4 - phase * 3 + 2 * (d - .5))
            rgb = blue;
          if (v >= inset && u < railWidth &&
              railWidth - u <= phase * 7 + 2 * (d - .5))
            rgb = 0x090709;
          if (v == 2 && u >= railWidth && x % 5 != 0)
            rgb = 0x090709;
        } else {
          // Dither across the sloped boundaries, including the subpixel tips.
          if (rim < 11 - tooth * .55 + 6 * (d - .5))
            rgb = blue;
          if (v >= cap && side - u <= tooth + 8 * (d - .5))
            rgb = 0x090709;
        }
        if (part == Part::Terminal && v < cap && u >= side - 8) {
          int dot = (u - side + 8) % 12;
          if (v == cap - 9 || (v == cap - 8 && dot % 3 == 0) || v == cap - 3 ||
              (v == cap - 4 && dot % 3 != 0) ||
              (v == cap - 2 && dot % 3 == 0) || (v == cap - 1 && dot > 1))
            rgb = 0x090709;
          if ((v == cap - 12 || v == cap - 7) && dot < 2)
            rgb = 0x30283d;
        }
        pixels[size_t(y) * w + x] = rgb;
      }
    }
  }
};
} // namespace acid
