// Small drawing helpers shared by the screens.
#pragma once

#include <cmath>
#include <string_view>
#include <vector>

#include "libraries/pico_graphics/pico_graphics.hpp"
#include "palette.hpp"

namespace draw
{
  using pimoroni::PicoGraphics;
  using pimoroni::Point;

  constexpr int W = 320;
  constexpr int H = 240;

  inline void pen(PicoGraphics &g, const Colour &c) { g.set_pen(c.r8(), c.g8(), c.b8()); }

  inline int width(PicoGraphics &g, std::string_view s, float scale)
  {
    return g.measure_text(s, scale);
  }

  // Text with a soft drop shadow, at x (left), y (top)
  inline void text(PicoGraphics &g, std::string_view s, int x, int y, float scale,
                   const Colour &fg, const Colour &shadow, int shadow_px = 2)
  {
    if (shadow_px > 0)
    {
      pen(g, shadow);
      g.text(s, Point(x + shadow_px, y + shadow_px), W, scale);
    }
    pen(g, fg);
    g.text(s, Point(x, y), W, scale);
  }

  inline void text_centre(PicoGraphics &g, std::string_view s, int y, float scale,
                          const Colour &fg, const Colour &shadow, int cx = W / 2, int shadow_px = 2)
  {
    text(g, s, cx - width(g, s, scale) / 2, y, scale, fg, shadow, shadow_px);
  }

  inline void text_right(PicoGraphics &g, std::string_view s, int right, int y, float scale,
                         const Colour &fg, const Colour &shadow, int shadow_px = 2)
  {
    text(g, s, right - width(g, s, scale), y, scale, fg, shadow, shadow_px);
  }

  // Filled ellipse as a polygon
  inline void ellipse(PicoGraphics &g, int cx, int cy, int rx, int ry)
  {
    std::vector<Point> pts;
    const int n = 28;
    for (int i = 0; i < n; ++i)
    {
      float a = 6.2831853f * i / n;
      pts.emplace_back(cx + (int)std::lround(rx * std::cos(a)), cy + (int)std::lround(ry * std::sin(a)));
    }
    g.polygon(pts);
  }

  inline float smoothstep(float x)
  {
    if (x <= 0)
      return 0;
    if (x >= 1)
      return 1;
    return x * x * (3 - 2 * x);
  }
}
