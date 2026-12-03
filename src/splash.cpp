#include "splash.hpp"
#include "config.hpp"
#include "draw.hpp"

#include <cmath>
#include <vector>

#include "libraries/bitmap_fonts/font8_data.hpp"

using namespace draw;

namespace
{
  // Scene colours
  const Colour GLOW{120, 64, 26};
  const Colour WAX{236, 222, 196};
  const Colour WAX_LIGHT{250, 242, 226};
  const Colour WAX_SHADE{204, 186, 158};
  const Colour POOL{252, 226, 168};
  const Colour PLATE{62, 44, 42};
  const Colour WICK{46, 32, 28};
  const Colour EMBER{255, 120, 40};
  const Colour FLAME_OUTER{255, 122, 22};
  const Colour FLAME_MID{255, 194, 60};
  const Colour FLAME_CORE{255, 248, 220};
  const Colour FLAME_BLUE{92, 118, 236};

  constexpr int CX = 160;      // candle centre
  constexpr int TOP = 158;     // top of the candle
  constexpr int BOTTOM = 226;  // bottom of the candle
  constexpr int HALF_W = 28;   // half the candle's width
  constexpr int FLAME_Y = 140; // flame base

  // Every colour passes through here so the whole scene can fade at the end
  struct Fade
  {
    const Colour &to;
    float amount;
    Colour operator()(const Colour &c) const { return palette::lerp(c, to, amount); }
  };

  // Teardrop flame: round bottom of radius r at (cx, cy), tip h above
  void flame(PicoGraphics &g, float cx, float cy, float r, float h, float sway)
  {
    std::vector<Point> pts;
    // lower half-circle, right to left
    for (int i = 0; i <= 10; ++i)
    {
      float a = 3.14159265f * i / 10;
      pts.emplace_back((int)std::lround(cx + r * std::cos(a)), (int)std::lround(cy + r * std::sin(a)));
    }
    // curved sides up to the tip, then back down (quadratic Bezier)
    float tx = cx + sway, ty = cy - h;
    auto curve = [&](float x0, float y0, float qx, float qy, float x1, float y1)
    {
      for (int i = 1; i <= 8; ++i)
      {
        float t = i / 8.0f, u = 1 - t;
        float x = u * u * x0 + 2 * u * t * qx + t * t * x1;
        float y = u * u * y0 + 2 * u * t * qy + t * t * y1;
        pts.emplace_back((int)std::lround(x), (int)std::lround(y));
      }
    };
    curve(cx - r, cy, cx - r * 0.95f + sway * 0.25f, cy - h * 0.55f, tx, ty);
    curve(tx, ty, cx + r * 0.95f + sway * 0.25f, cy - h * 0.55f, cx + r, cy);
    g.polygon(pts);
  }

  // Cheap repeatable wobble for the flicker
  float wobble(float t)
  {
    return 0.6f * std::sin(t * 0.0131f) + 0.3f * std::sin(t * 0.0337f + 1.3f) + 0.25f * std::sin(t * 0.0719f + 0.4f);
  }
}

void splash::draw(PicoGraphics &g, uint32_t t_ms, const Colour &fade_to)
{
  const float t = (float)t_ms;
  const float fade_start = cfg::SPLASH_MS - 600.0f;
  Fade f{fade_to, smoothstep((t - fade_start) / 600.0f)};

  // Flame lights over the first half second
  float grow = smoothstep(t / 500.0f);
  float flick = 1.0f + 0.07f * wobble(t);
  float sway = 2.5f * std::sin(t * 0.0093f) + 1.2f * std::sin(t * 0.0251f);

  // Background and warm glow around the flame
  pen(g, f(palette::NIGHT));
  g.clear();
  float glow_y = FLAME_Y - 18;
  const int rings = 24;
  for (int i = 0; i < rings; ++i)
  {
    float k = (i + 1) / (float)rings;
    float radius = (100 - i * 4) * (0.94f + 0.06f * flick) * grow;
    if (radius < 1)
      continue;
    pen(g, f(palette::lerp(palette::NIGHT, GLOW, k * k * 0.9f * grow)));
    g.circle(Point(CX, (int)glow_y), (int)radius);
  }

  // Plate and candle
  pen(g, f(PLATE));
  ellipse(g, CX, BOTTOM + 2, HALF_W + 24, 9);
  pen(g, f(WAX));
  g.rectangle(pimoroni::Rect(CX - HALF_W, TOP, HALF_W * 2, BOTTOM - TOP));
  pen(g, f(WAX_LIGHT));
  g.rectangle(pimoroni::Rect(CX - HALF_W + 5, TOP + 4, 8, BOTTOM - TOP - 8));
  pen(g, f(WAX_SHADE));
  g.rectangle(pimoroni::Rect(CX + HALF_W - 11, TOP, 11, BOTTOM - TOP));
  pen(g, f(WAX));
  ellipse(g, CX, BOTTOM, HALF_W, 6);
  // a drip down the front
  pen(g, f(WAX_LIGHT));
  g.rectangle(pimoroni::Rect(CX + 8, TOP, 6, 22));
  g.circle(Point(CX + 11, TOP + 22), 3);
  // top of the candle with a little melted pool, glowing as the flame grows
  pen(g, f(WAX_LIGHT));
  ellipse(g, CX, TOP, HALF_W, 7);
  pen(g, f(palette::lerp(WAX_LIGHT, POOL, grow)));
  ellipse(g, CX, TOP + 1, HALF_W - 8, 4);

  // Wick
  pen(g, f(WICK));
  g.thick_line(Point(CX, TOP), Point(CX + 1, FLAME_Y + 4), 3);
  pen(g, f(EMBER));
  g.circle(Point(CX + 1, FLAME_Y + 4), 2);

  // Flame: outer, middle and core layers, plus a blue base
  if (grow > 0.02f)
  {
    float h = 44.0f * flick * grow;
    float r = 10.0f * std::sqrt(grow);
    pen(g, f(FLAME_OUTER));
    flame(g, CX, FLAME_Y, r, h, sway);
    pen(g, f(FLAME_BLUE));
    g.circle(Point(CX, FLAME_Y + (int)(r * 0.5f)), (int)(r * 0.45f));
    pen(g, f(FLAME_MID));
    flame(g, CX, FLAME_Y + 1, r * 0.7f, h * 0.72f, sway * 0.8f);
    pen(g, f(FLAME_CORE));
    flame(g, CX, FLAME_Y + 2, r * 0.4f, h * 0.42f, sway * 0.6f);
  }

  // Title fades in
  float title = smoothstep((t - 700.0f) / 800.0f);
  if (title > 0)
  {
    Colour title_col = palette::lerp(palette::NIGHT, palette::CREAM, title);
    Colour title_shadow = palette::lerp(palette::NIGHT, Colour{8, 4, 10}, title);
    g.set_font("cursive");
    g.set_thickness(2);
    text_centre(g, "Wax Melt Monitor", 30, 0.92f, f(title_col), f(title_shadow), W / 2, 0);
    g.set_thickness(1);
  }
  float version = smoothstep((t - 1300.0f) / 700.0f);
  if (version > 0)
  {
    g.set_font(&font8);
    Colour v_col = palette::lerp(palette::NIGHT, palette::GOLD, version);
    text_centre(g, "2.0", 56, 3.0f, f(v_col), f(palette::NIGHT), W / 2, 0);
  }
}
