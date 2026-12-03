#include "ui.hpp"
#include "config.hpp"
#include "draw.hpp"

#include <cstdio>

#include "libraries/bitmap_fonts/font8_data.hpp"
#include "libraries/bitmap_fonts/font14_outline_data.hpp"

using namespace draw;

namespace
{
  // Layout (pixels). Buttons: A top-left, B bottom-left, X top-right, Y bottom-right.
  constexpr int MARGIN = 8;
  constexpr int LABEL_TOP_Y = 6;
  constexpr int LABEL_BOTTOM_Y = H - 6 - 16;
  constexpr int TITLE_Y = 32;
  constexpr int TEMP_MID_Y = 84; // vertical middle of the big number
  constexpr float BIG_SCALE = 2.3f;
  constexpr int BIG_THICK = 5;
  constexpr int STATUS_Y = 120;
  constexpr int POUR_Y = 142;
  constexpr int TIMER_CAPTION_Y = 166;
  constexpr int TIMER_VALUE_Y = 184;

  // A button label in a corner. "Highlight" draws it in a pill, for the
  // button that matters right now.
  void label(PicoGraphics &g, const char *s, bool left, bool top, const Colour &fg,
             const Colour &shadow, bool highlight = false, const Colour *pill_bg = nullptr)
  {
    g.set_font(&font8);
    int y = top ? LABEL_TOP_Y : LABEL_BOTTOM_Y;
    int w = width(g, s, 2);
    int x = left ? MARGIN : W - MARGIN - w;
    if (highlight && pill_bg)
    {
      pen(g, fg);
      g.rectangle(pimoroni::Rect(x - 5, y - 3, w + 9, 21));
      text(g, s, x, y, 2, *pill_bg, *pill_bg, 0);
      return;
    }
    text(g, s, x, y, 2, fg, shadow, 1);
  }

  // Hollow degree ring (the small font has no degree sign)
  void ring(PicoGraphics &g, int x, int y, int r, int hole, const Colour &fg, const Colour &shadow,
            const Colour &bg, int shadow_px)
  {
    if (shadow_px)
    {
      pen(g, shadow);
      g.circle(Point(x + shadow_px, y + shadow_px), r);
    }
    pen(g, fg);
    g.circle(Point(x, y), r);
    pen(g, bg);
    g.circle(Point(x, y), hole);
  }

  // Centred small text with a degree ring between two parts, e.g. "Pour at 62" ° ""
  void text_centre_deg(PicoGraphics &g, const char *before, const char *after, int y, int cx,
                       const Colour &fg, const Colour &shadow, const Colour &bg)
  {
    g.set_font(&font8);
    const int ring_w = 9;
    int wb = width(g, before, 2), wa = after[0] ? width(g, after, 2) : 0;
    int x = cx - (wb + ring_w + wa) / 2;
    text(g, before, x, y, 2, fg, shadow, 1);
    ring(g, x + wb + 4, y + 3, 3, 1, fg, shadow, bg, 1);
    if (after[0])
      text(g, after, x + wb + ring_w, y, 2, fg, shadow, 1);
  }
}

void ui::format_time(char *buf, int len, uint32_t ms)
{
  uint32_t s = ms / 1000;
  if (s >= 3600)
    snprintf(buf, len, "%lu:%02lu:%02lu", (unsigned long)(s / 3600), (unsigned long)(s / 60 % 60), (unsigned long)(s % 60));
  else
    snprintf(buf, len, "%02lu:%02lu", (unsigned long)(s / 60), (unsigned long)(s % 60));
}

void ui::draw_main(PicoGraphics &g, const MainView &v)
{
  const Colour fg = palette::text_on(v.bg);
  const Colour shadow = palette::shadow_on(v.bg);
  const Colour muted = palette::lerp(fg, v.bg, 0.35f);
  char buf[32];

  pen(g, v.bg);
  g.clear();

  // Button labels
  label(g, v.timer_running ? "Stop" : (v.timer_started ? "Resume" : "Start"), true, true, fg, shadow);
  label(g, "Reset", true, false, muted, shadow);
  label(g, "Reset", false, true, muted, shadow);
  label(g, "Quiet", false, false, v.alerting ? fg : muted, shadow, v.alerting, &v.bg);

  // Title
  g.set_font(&font8);
  text_centre(g, "Wax Melt Monitor 2.0", TITLE_Y, 2, muted, shadow, W / 2, 1);

  // Big temperature in a smooth font, with a degree ring and C
  if (v.probe_ok)
    snprintf(buf, sizeof(buf), "%.1f", v.celsius);
  else
    snprintf(buf, sizeof(buf), "--.-");
  g.set_font("sans");
  g.set_thickness(BIG_THICK);
  int tw = width(g, buf, BIG_SCALE);
  const int unit_w = 44;
  int x = (W - tw - unit_w) / 2;
  text(g, buf, x, TEMP_MID_Y, BIG_SCALE, fg, shadow, 3);
  g.set_thickness(1);
  int rx = x + tw + 12;
  ring(g, rx, TEMP_MID_Y - 18, 7, 3, fg, shadow, v.bg, 2);
  g.set_font(&font8);
  text(g, "C", rx + 10, TEMP_MID_Y - 26, 3, fg, shadow, 2);

  // Status and setpoint
  text_centre(g, v.status, STATUS_Y, 2, fg, shadow, W / 2, 1);
  snprintf(buf, sizeof(buf), "Pour at %.0f", v.setpoint);
  text_centre_deg(g, buf, "", POUR_Y, W / 2, muted, shadow, v.bg);

  // Timers: manual on the left (A/B), time at temperature on the right (X)
  text_centre(g, "Timer", TIMER_CAPTION_Y, 2, muted, shadow, W / 4, 1);
  snprintf(buf, sizeof(buf), "Time at %.0f", v.setpoint);
  text_centre_deg(g, buf, "", TIMER_CAPTION_Y, 3 * W / 4, muted, shadow, v.bg);

  g.set_font(&font14_outline);
  format_time(buf, sizeof(buf), v.timer_ms);
  text_centre(g, buf, TIMER_VALUE_Y, 2, v.timer_running || v.timer_started ? fg : muted, shadow, W / 4, 2);
  format_time(buf, sizeof(buf), v.hot_ms);
  text_centre(g, buf, TIMER_VALUE_Y, 2, v.hot_running || v.hot_ms ? fg : muted, shadow, 3 * W / 4, 2);
}

void ui::draw_setpoint(PicoGraphics &g, const SetpointView &v)
{
  const Colour fg = palette::text_on(v.bg);
  const Colour shadow = palette::shadow_on(v.bg);
  const Colour muted = palette::lerp(fg, v.bg, 0.35f);
  char buf[32];

  pen(g, v.bg);
  g.clear();

  label(g, "+1", true, true, fg, shadow);
  label(g, "-1", true, false, fg, shadow);
  label(g, "Save", false, true, fg, shadow);
  label(g, "Cancel", false, false, fg, shadow);

  g.set_font(&font8);
  text_centre(g, "Pour temperature", 46, 2, fg, shadow, W / 2, 1);

  snprintf(buf, sizeof(buf), "%.0f", v.setpoint);
  g.set_font("sans");
  g.set_thickness(BIG_THICK + 1);
  const float scale = BIG_SCALE * 1.3f;
  int tw = width(g, buf, scale);
  int x = (W - tw - 24) / 2;
  const int mid_y = 112;
  text(g, buf, x, mid_y, scale, fg, shadow, 3);
  g.set_thickness(1);
  ring(g, x + tw + 14, mid_y - 26, 8, 4, fg, shadow, v.bg, 2);

  snprintf(buf, sizeof(buf), "Was %.0f", v.saved_setpoint);
  text_centre_deg(g, buf, "", 168, W / 2, muted, shadow, v.bg);
  g.set_font(&font8);
  text_centre(g, "Saves by itself after 10 s", 190, 2, muted, shadow, W / 2, 1);
}
