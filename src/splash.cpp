#include "splash.hpp"
#include "config.hpp"
#include "draw.hpp"
#include "logo.hpp"

#include <cmath>
#include <vector>

#include "libraries/bitmap_fonts/font8_data.hpp"

using namespace draw;

// Two scenes: the Holme Valley Hygge badge (LOGO_MS), then a jar candle lighting
// up on a table in a snowy night, with the title. The end fades to the main screen.
namespace
{
  constexpr float LOGO_MS = 2000.0f;

  // Night scene
  const Colour SKY{20, 22, 44};
  const Colour GLOW{132, 72, 34};
  const Colour STAR{200, 206, 232};
  const Colour MOUNTAIN_FAR{58, 66, 100};
  const Colour MOUNTAIN_NEAR{40, 46, 74};
  const Colour SNOW{214, 222, 240};
  const Colour SNOW_SHADE{150, 160, 196};
  const Colour FOREST{16, 32, 30};
  const Colour FLAKE{236, 240, 250};

  // Table, wood slice and decorations
  const Colour TABLE{104, 64, 40};
  const Colour TABLE_LINE{74, 44, 28};
  const Colour TABLE_EDGE{70, 42, 26};
  const Colour BARK{84, 54, 34};
  const Colour SLICE{200, 154, 104};
  const Colour SLICE_RING{176, 128, 82};
  const Colour NEEDLE{46, 98, 58};
  const Colour NEEDLE_LIGHT{78, 136, 76};
  const Colour TWIG{92, 60, 36};
  const Colour CONE{118, 74, 40};
  const Colour CONE_DARK{78, 46, 24};

  // Amber jar and label
  const Colour AMBER{150, 66, 18};
  const Colour AMBER_DARK{98, 40, 12};
  const Colour AMBER_LIGHT{220, 134, 58};
  const Colour AMBER_LIT{236, 150, 64};
  const Colour RIM{196, 110, 46};
  const Colour WAX{236, 222, 196};
  const Colour POOL{252, 226, 168};
  const Colour KRAFT{216, 186, 140};
  const Colour KRAFT_SHADE{176, 146, 104};
  const Colour LABEL_INK{62, 42, 30};

  // Flame
  const Colour WICK{46, 32, 28};
  const Colour EMBER{255, 120, 40};
  const Colour FLAME_OUTER{255, 122, 22};
  const Colour FLAME_MID{255, 194, 60};
  const Colour FLAME_CORE{255, 248, 220};
  const Colour FLAME_BLUE{92, 118, 236};

  constexpr int CX = 160;       // jar centre
  constexpr int JAR_TOP = 140;  // jar opening
  constexpr int JAR_BOT = 214;  // jar base
  constexpr int JAR_HW = 40;    // half the jar's width
  constexpr int FLAME_Y = 134;  // flame base
  constexpr int HORIZON = 192;  // back edge of the table

  // Every colour passes through here: first towards the night (for fading in
  // and out between scenes), then towards the next screen's colour.
  struct Fade
  {
    float dark;
    const Colour &to;
    float amount;
    Colour operator()(const Colour &c) const
    {
      return palette::lerp(palette::lerp(c, palette::NIGHT, dark), to, amount);
    }
  };

  // Repeatable pseudo-random number 0..1 for index i
  float rnd(int i)
  {
    uint32_t x = (uint32_t)i * 2654435761u + 12345u;
    x ^= x >> 13;
    x *= 0x5bd1e995u;
    x ^= x >> 15;
    return (x & 0xffff) / 65535.0f;
  }

  // Teardrop flame: round bottom of radius r at (cx, cy), tip h above
  void flame(PicoGraphics &g, float cx, float cy, float r, float h, float sway)
  {
    std::vector<Point> pts;
    for (int i = 0; i <= 10; ++i)
    {
      float a = 3.14159265f * i / 10;
      pts.emplace_back((int)std::lround(cx + r * std::cos(a)), (int)std::lround(cy + r * std::sin(a)));
    }
    float tx = cx + sway, ty = cy - h;
    auto curve = [&](float x0, float y0, float qx, float qy, float x1, float y1)
    {
      for (int i = 1; i <= 8; ++i)
      {
        float t = i / 8.0f, u = 1 - t;
        pts.emplace_back((int)std::lround(u * u * x0 + 2 * u * t * qx + t * t * x1),
                         (int)std::lround(u * u * y0 + 2 * u * t * qy + t * t * y1));
      }
    };
    curve(cx - r, cy, cx - r * 0.95f + sway * 0.25f, cy - h * 0.55f, tx, ty);
    curve(tx, ty, cx + r * 0.95f + sway * 0.25f, cy - h * 0.55f, cx + r, cy);
    g.polygon(pts);
  }

  float wobble(float t)
  {
    return 0.6f * std::sin(t * 0.0131f) + 0.3f * std::sin(t * 0.0337f + 1.3f) + 0.25f * std::sin(t * 0.0719f + 0.4f);
  }

  // A mountain range: peaks given as (x, y) pairs, filled down to the horizon,
  // with snow caps reaching cap px below each peak.
  void mountains(PicoGraphics &g, const Fade &f, const int (*peaks)[2], int n, const Colour &rock, int cap)
  {
    std::vector<Point> pts;
    pts.emplace_back(0, HORIZON);
    for (int i = 0; i < n; ++i)
      pts.emplace_back(peaks[i][0], peaks[i][1]);
    pts.emplace_back(W, HORIZON);
    pen(g, f(rock));
    g.polygon(pts);
    // snow caps: a small jagged triangle under each peak that is high enough
    for (int i = 1; i < n - 1; ++i)
    {
      int x = peaks[i][0], y = peaks[i][1];
      if (y > peaks[i - 1][1] || y > peaks[i + 1][1])
        continue; // not a peak
      auto along = [&](int j, float k) { return Point(x + (int)((peaks[j][0] - x) * k), y + (int)((peaks[j][1] - y) * k)); };
      float kl = std::fmin(1.0f, (float)cap / (peaks[i - 1][1] - y));
      float kr = std::fmin(1.0f, (float)cap / (peaks[i + 1][1] - y));
      Point l = along(i - 1, kl), r = along(i + 1, kr);
      std::vector<Point> snow{Point(x, y), r, Point(x + (r.x - x) / 2, y + cap * 2 / 3), Point(x, y + cap), Point(x + (l.x - x) / 2, y + cap * 2 / 3), l};
      pen(g, f(SNOW));
      g.polygon(snow);
      pen(g, f(SNOW_SHADE)); // shaded right side
      g.triangle(Point(x, y), r, Point(x + (r.x - x) / 2, y + cap * 2 / 3));
    }
  }

  // Simple dark pine silhouette for the forest
  void forest_pine(PicoGraphics &g, int x, int base, int h)
  {
    for (int i = 0; i < 4; ++i)
    {
      int bottom = base - i * h / 5;
      int top = i == 3 ? base - h : bottom - h * 2 / 5;
      int half = h * (26 - i * 5) / 100;
      g.triangle(Point(x - half, bottom), Point(x + half, bottom), Point(x, top));
    }
  }

  // One pine twig with needles, from (x0, y0) to (x1, y1)
  void twig(PicoGraphics &g, const Fade &f, float x0, float y0, float x1, float y1, float needle)
  {
    float dx = x1 - x0, dy = y1 - y0, len = std::sqrt(dx * dx + dy * dy);
    float ux = dx / len, uy = dy / len, nx = -uy, ny = ux;
    int n = (int)(len / 2.2f);
    for (int i = 0; i < n; ++i)
    {
      float k = (float)i / (n - 1);
      float px = x0 + dx * k, py = y0 + dy * k;
      float nl = needle * (0.55f + 0.45f * std::sin(3.14159f * (0.15f + 0.85f * k)));
      for (int side = -1; side <= 1; side += 2)
      {
        float ex = px + (nx * side * 0.8f + ux * 0.6f) * nl;
        float ey = py + (ny * side * 0.8f + uy * 0.6f) * nl;
        pen(g, f((i + side) % 4 == 0 ? NEEDLE_LIGHT : NEEDLE));
        g.line(Point((int)std::lround(px), (int)std::lround(py)), Point((int)std::lround(ex), (int)std::lround(ey)));
      }
    }
    pen(g, f(TWIG));
    g.line(Point((int)x0, (int)y0), Point((int)x1, (int)y1));
  }

  // A pine sprig lying on the table: a main twig with two side shoots
  void sprig(PicoGraphics &g, const Fade &f, float x0, float y0, float x1, float y1)
  {
    float dx = x1 - x0, dy = y1 - y0;
    twig(g, f, x0 + dx * 0.35f, y0 + dy * 0.35f, x0 + dx * 0.62f, y0 + dy * 0.35f - 15, 7);
    twig(g, f, x0 + dx * 0.55f, y0 + dy * 0.55f, x0 + dx * 0.80f, y0 + dy * 0.55f + 10, 6);
    twig(g, f, x0, y0, x1, y1, 9);
  }

  // A pine cone lying on its side: rows of overlapping scales, tapering to the tip
  void pine_cone(PicoGraphics &g, const Fade &f, int x, int y)
  {
    pen(g, f(TWIG));
    g.thick_line(Point(x - 20, y + 1), Point(x - 14, y + 1), 2); // stalk
    for (int i = 0; i < 8; ++i)
    {
      float k = i / 7.0f;
      int px = x - 13 + i * 4;
      float r = 9.0f * std::sin(3.14159f * (0.18f + 0.78f * k)) * (1.0f - 0.25f * k);
      for (int j = -1; j <= 1; ++j)
      {
        int sy = y + (int)std::lround(j * r * 0.55f), sx = px + (j == 0 ? 1 : 0);
        int sr = (int)std::lround(r * (j == 0 ? 0.55f : 0.45f));
        if (sr < 1)
          sr = 1;
        pen(g, f(CONE_DARK));
        g.circle(Point(sx, sy), sr + 1);
        pen(g, f(i % 2 ? CONE : palette::lerp(CONE, SLICE, 0.25f)));
        g.circle(Point(sx - 1, sy - 1), sr);
      }
    }
  }

  void logo_scene(PicoGraphics &g, float t)
  {
    float in = smoothstep(t / 450.0f), out = smoothstep((t - (LOGO_MS - 450.0f)) / 450.0f);
    Fade f{1.0f - in * (1.0f - out), palette::NIGHT, 0.0f};
    pen(g, palette::NIGHT);
    g.clear();
    logo::badge(g, W / 2, 96, 76, f);
    g.set_font("cursive");
    g.set_thickness(2);
    text_centre(g, "Holme Valley Hygge", 206, 0.82f, f(palette::CREAM), f(Colour{8, 4, 10}), W / 2, 0);
    g.set_thickness(1);
  }

  void candle_scene(PicoGraphics &g, float t, float tl, const Colour &fade_to)
  {
    const float fade_start = cfg::SPLASH_MS - 600.0f;
    Fade f{1.0f - smoothstep(tl / 350.0f), fade_to, smoothstep((t - fade_start) / 600.0f)};

    float grow = smoothstep((tl - 250.0f) / 500.0f); // the flame lights
    float flick = 1.0f + 0.07f * wobble(tl);
    float sway = 2.5f * std::sin(tl * 0.0093f) + 1.2f * std::sin(tl * 0.0251f);

    // Sky, stars and the candle's glow
    pen(g, f(SKY));
    g.clear();
    for (int i = 0; i < 26; ++i)
    {
      int sx = (int)(rnd(i) * W), sy = (int)(rnd(i + 100) * 110);
      float tw = 0.55f + 0.45f * std::sin(tl * 0.004f + i * 1.7f);
      pen(g, f(palette::lerp(SKY, STAR, tw * (0.4f + 0.6f * rnd(i + 200)))));
      g.pixel(Point(sx, sy));
    }
    const int rings = 24;
    for (int i = 0; i < rings; ++i)
    {
      float k = (i + 1) / (float)rings;
      float radius = (130 - i * 5) * (0.94f + 0.06f * flick) * grow;
      if (radius < 1)
        continue;
      pen(g, f(palette::lerp(SKY, GLOW, k * k * 0.85f * grow)));
      g.circle(Point(CX, FLAME_Y - 16), (int)radius);
    }

    // Snowy mountains, far and near, then the forest
    static const int far_peaks[][2] = {{0, 136}, {38, 112}, {70, 128}, {112, 96}, {150, 124}, {176, 116}, {214, 92}, {256, 122}, {290, 104}, {320, 124}};
    static const int near_peaks[][2] = {{0, 158}, {30, 140}, {66, 160}, {104, 150}, {140, 170}, {196, 166}, {236, 142}, {272, 158}, {304, 136}, {320, 146}};
    // the glow warms the mountains a little as the candle lights
    Colour warm_far = palette::lerp(MOUNTAIN_FAR, GLOW, 0.12f * grow);
    Colour warm_near = palette::lerp(MOUNTAIN_NEAR, GLOW, 0.10f * grow);
    mountains(g, f, far_peaks, 10, warm_far, 12);
    mountains(g, f, near_peaks, 10, warm_near, 9);
    pen(g, f(FOREST));
    for (int i = 0; i < 22; ++i)
    {
      int x = (int)(i * 15.2f + rnd(i + 300) * 8);
      if (x > 96 && x < 224)
        continue; // keep the middle clear behind the candle
      int h = 26 + (int)(rnd(i + 400) * 26);
      forest_pine(g, x, HORIZON + 2, h);
    }

    // Plank table
    pen(g, f(TABLE));
    g.rectangle(pimoroni::Rect(0, HORIZON, W, H - HORIZON));
    pen(g, f(TABLE_EDGE));
    g.rectangle(pimoroni::Rect(0, HORIZON, W, 2));
    pen(g, f(TABLE_LINE));
    for (int y : {206, 222})
      g.rectangle(pimoroni::Rect(0, y, W, 1));
    for (int i = 0; i < 6; ++i)
    {
      int y = i < 2 ? HORIZON + 2 : (i < 4 ? 207 : 223);
      int x = (int)(rnd(i + 500) * W);
      g.rectangle(pimoroni::Rect(x, y, 1, 14));
    }
    // the table catches the candle light
    pen(g, f(palette::lerp(TABLE, AMBER_LIT, 0.28f * grow)));
    ellipse(g, CX, 224, 96, 14);

    // Pine sprig on the left, pine cone on the right
    sprig(g, f, 20, 226, 102, 212);
    pine_cone(g, f, 262, 222);

    // Wood slice under the jar
    pen(g, f(BARK));
    ellipse(g, CX, JAR_BOT + 6, JAR_HW + 20, 11);
    pen(g, f(SLICE));
    ellipse(g, CX, JAR_BOT + 3, JAR_HW + 17, 9);
    pen(g, f(SLICE_RING));
    ellipse(g, CX, JAR_BOT + 3, JAR_HW + 4, 6);
    pen(g, f(SLICE));
    ellipse(g, CX, JAR_BOT + 3, JAR_HW - 6, 4);

    // Amber jar, lit from inside as the flame grows
    Colour amber = palette::lerp(AMBER, AMBER_LIT, 0.25f * grow);
    pen(g, f(amber));
    g.rectangle(pimoroni::Rect(CX - JAR_HW, JAR_TOP, JAR_HW * 2, JAR_BOT - JAR_TOP));
    ellipse(g, CX, JAR_BOT, JAR_HW, 6);
    for (int i = 0; i < 6; ++i) // glow near the top, fading down the glass
    {
      pen(g, f(palette::lerp(amber, AMBER_LIT, (0.6f - i * 0.1f) * grow)));
      g.rectangle(pimoroni::Rect(CX - JAR_HW, JAR_TOP + i * 3, JAR_HW * 2, 3));
    }
    pen(g, f(AMBER_DARK));
    g.rectangle(pimoroni::Rect(CX + JAR_HW - 10, JAR_TOP, 10, JAR_BOT - JAR_TOP));
    g.rectangle(pimoroni::Rect(CX - JAR_HW, JAR_TOP, 3, JAR_BOT - JAR_TOP));
    pen(g, f(AMBER_LIGHT));
    g.rectangle(pimoroni::Rect(CX - JAR_HW + 6, JAR_TOP + 6, 4, JAR_BOT - JAR_TOP - 12));
    g.rectangle(pimoroni::Rect(CX - JAR_HW + 13, JAR_TOP + 8, 1, JAR_BOT - JAR_TOP - 22));

    // Kraft label: tiny logo and "100% SOY WAX"
    const int lx = CX - JAR_HW + 4, lw = JAR_HW * 2 - 8, ly = 158, lh = 46;
    pen(g, f(KRAFT));
    g.rectangle(pimoroni::Rect(lx, ly, lw, lh));
    pen(g, f(KRAFT_SHADE));
    g.rectangle(pimoroni::Rect(lx + lw - 8, ly, 8, lh));
    g.rectangle(pimoroni::Rect(lx, ly, lw, 1));
    g.rectangle(pimoroni::Rect(lx, ly + lh - 1, lw, 1));
    logo::mark(g, CX - 2, ly + 16, 17, f(LABEL_INK), f(LABEL_INK));
    g.set_font(&font8);
    text_centre(g, "100% SOY WAX", ly + 32, 1.0f, f(LABEL_INK), f(LABEL_INK), CX - 2, 0);

    // Opening: glass rim and the wax surface
    pen(g, f(RIM));
    ellipse(g, CX, JAR_TOP, JAR_HW, 8);
    pen(g, f(palette::lerp(WAX, POOL, grow)));
    ellipse(g, CX, JAR_TOP + 1, JAR_HW - 4, 6);

    // Wick and flame
    pen(g, f(WICK));
    g.thick_line(Point(CX, JAR_TOP + 1), Point(CX + 1, FLAME_Y + 4), 3);
    pen(g, f(EMBER));
    g.circle(Point(CX + 1, FLAME_Y + 4), 2);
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

    // Gentle snowfall
    for (int i = 0; i < 34; ++i)
    {
      float speed = 0.012f + 0.014f * rnd(i + 600);
      float y = std::fmod(rnd(i + 700) * 260.0f + tl * speed, 260.0f) - 10.0f;
      if (y > HORIZON)
        continue;
      float x = rnd(i + 800) * W + 6.0f * std::sin(tl * 0.0015f + i);
      pen(g, f(palette::lerp(SKY, FLAKE, 0.55f + 0.45f * rnd(i + 900))));
      if (rnd(i + 1000) > 0.6f)
        g.circle(Point((int)x, (int)y), 1);
      else
        g.pixel(Point((int)x, (int)y));
    }

    // Title fades in
    float title = smoothstep((tl - 700.0f) / 800.0f);
    if (title > 0)
    {
      g.set_font("cursive");
      g.set_thickness(2);
      text_centre(g, "Wax Melt Monitor", 30, 0.92f, f(palette::lerp(SKY, palette::CREAM, title)),
                  f(palette::lerp(SKY, Colour{8, 4, 10}, title)), W / 2, 0);
      g.set_thickness(1);
    }
    float version = smoothstep((tl - 1300.0f) / 700.0f);
    if (version > 0)
    {
      g.set_font(&font8);
      text_centre(g, cfg::VERSION, 56, 3.0f, f(palette::lerp(SKY, palette::GOLD, version)), f(SKY), W / 2, 0);
    }
  }
}

void splash::draw(PicoGraphics &g, uint32_t t_ms, const Colour &fade_to)
{
  const float t = (float)t_ms;
  if (t < LOGO_MS)
    logo_scene(g, t);
  else
    candle_scene(g, t, t - LOGO_MS, fade_to);
}
