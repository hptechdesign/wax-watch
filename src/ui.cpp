#include "ui.hpp"
#include "config.hpp"
#include "draw.hpp"

#include <cstdio>
#include <cstring>
#include <string>

#include "libraries/bitmap_fonts/font8_data.hpp"
#include "libraries/bitmap_fonts/font14_outline_data.hpp"

using namespace draw;

namespace
{
  // Layout (pixels). Buttons: A top-left, B bottom-left, X top-right, Y bottom-right.
  constexpr int MARGIN = 8;
  constexpr int LABEL_TOP_Y = 6;
  constexpr int LABEL_BOTTOM_Y = H - 6 - 16;
  constexpr int STEPS_Y = 38;
  constexpr int TEMP_MID_Y = 84; // vertical middle of the big number
  constexpr float BIG_SCALE = 2.3f;
  constexpr int BIG_THICK = 5;
  constexpr int LINE1_Y = 120;
  constexpr int LINE2_Y = 142;
  constexpr int PANEL_CAPTION_Y = 166;
  constexpr int PANEL_VALUE_Y = 184;
  constexpr int RING_W = 9; // room for a small degree ring

  // A button label in a corner. "Highlight" draws it in a pill, for the
  // button that matters right now.
  void label(PicoGraphics &g, const char *s, bool left, bool top, const Colour &fg,
             const Colour &shadow, bool highlight = false, const Colour *pill_bg = nullptr)
  {
    if (!s || !s[0])
      return;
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

  // Small text (font8, scale 2) where '^' draws a degree ring
  int deg_width(PicoGraphics &g, const char *s)
  {
    g.set_font(&font8);
    int w = 0;
    std::string part;
    for (const char *p = s;; ++p)
    {
      if (*p == '^' || *p == 0)
      {
        if (!part.empty())
          w += width(g, part, 2);
        part.clear();
        if (*p == 0)
          break;
        w += RING_W;
      }
      else
        part += *p;
    }
    return w;
  }

  void deg_text(PicoGraphics &g, const char *s, int x, int y, const Colour &fg, const Colour &shadow,
                const Colour &bg, int shadow_px = 1)
  {
    g.set_font(&font8);
    std::string part;
    for (const char *p = s;; ++p)
    {
      if (*p == '^' || *p == 0)
      {
        if (!part.empty())
        {
          text(g, part, x, y, 2, fg, shadow, shadow_px);
          x += width(g, part, 2);
        }
        part.clear();
        if (*p == 0)
          break;
        ring(g, x + 4, y + 3, 3, 1, fg, shadow, bg, shadow_px);
        x += RING_W;
      }
      else
        part += *p;
    }
  }

  void deg_text_centre(PicoGraphics &g, const char *s, int y, int cx, const Colour &fg,
                       const Colour &shadow, const Colour &bg)
  {
    deg_text(g, s, cx - deg_width(g, s) / 2, y, fg, shadow, bg);
  }

  // Five dots for the steps: done ones filled small, the current one large
  void step_dots(PicoGraphics &g, int step, const Colour &fg, const Colour &muted, const Colour &bg)
  {
    const int gap = 22, x0 = W / 2 - 2 * gap;
    pen(g, muted);
    g.rectangle(pimoroni::Rect(x0, STEPS_Y - 1, 4 * gap, 2));
    for (int i = 0; i < 5; ++i)
    {
      int x = x0 + i * gap;
      if (i == step)
      {
        pen(g, fg);
        g.circle(Point(x, STEPS_Y), 6);
      }
      else if (i < step)
      {
        pen(g, fg);
        g.circle(Point(x, STEPS_Y), 4);
      }
      else
      {
        pen(g, muted);
        g.circle(Point(x, STEPS_Y), 4);
        pen(g, bg);
        g.circle(Point(x, STEPS_Y), 2);
      }
    }
  }

  // Word-wrap s into lines no wider than max_w (font8 scale 2); returns the count
  int wrap(PicoGraphics &g, const char *s, int max_w, std::string *lines, int max_lines)
  {
    g.set_font(&font8);
    int n = 0;
    std::string line, word;
    auto flush_word = [&]()
    {
      if (word.empty())
        return;
      std::string trial = line.empty() ? word : line + " " + word;
      if (width(g, trial, 2) > max_w && !line.empty())
      {
        if (n < max_lines)
          lines[n++] = line;
        line = word;
      }
      else
        line = trial;
      word.clear();
    };
    for (const char *p = s;; ++p)
    {
      if (*p == ' ' || *p == 0)
      {
        flush_word();
        if (*p == 0)
          break;
      }
      else
        word += *p;
    }
    if (!line.empty() && n < max_lines)
      lines[n++] = line;
    return n;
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
  label(g, v.a_label, true, true, fg, shadow);
  label(g, v.timer_running ? "Stop" : (v.timer_started ? "Resume" : "Start"), true, false, muted, shadow);
  label(g, "New batch", false, true, muted, shadow);
  label(g, v.alerting ? "Quiet" : "Menu", false, false, v.alerting ? fg : muted, shadow, v.alerting, &v.bg);

  step_dots(g, v.step, fg, muted, v.bg);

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

  // What's happening, and what's next
  deg_text_centre(g, v.line1, LINE1_Y, W / 2, fg, shadow, v.bg);
  deg_text_centre(g, v.line2, LINE2_Y, W / 2, muted, shadow, v.bg);

  // Timer on the left (B), the step's own panel on the right
  g.set_font(&font8);
  text_centre(g, "Timer", PANEL_CAPTION_Y, 2, muted, shadow, W / 4, 1);
  deg_text_centre(g, v.panel_caption, PANEL_CAPTION_Y, 3 * W / 4, muted, shadow, v.bg);

  g.set_font(&font14_outline);
  format_time(buf, sizeof(buf), v.timer_ms);
  text_centre(g, buf, PANEL_VALUE_Y, 2, v.timer_running || v.timer_started ? fg : muted, shadow, W / 4, 2);

  // Panel value: big outline font, unless it contains a degree sign
  if (std::strchr(v.panel_value, '^'))
  {
    // e.g. "85^": big number plus a ring
    std::string num(v.panel_value, (size_t)(std::strchr(v.panel_value, '^') - v.panel_value));
    g.set_font(&font14_outline);
    int nw = width(g, num, 2);
    int px = 3 * W / 4 - (nw + 12) / 2;
    text(g, num, px, PANEL_VALUE_Y, 2, v.panel_active ? fg : muted, shadow, 2);
    ring(g, px + nw + 6, PANEL_VALUE_Y + 5, 4, 2, v.panel_active ? fg : muted, shadow, v.bg, 1);
  }
  else
    text_centre(g, v.panel_value, PANEL_VALUE_Y, 2, v.panel_active ? fg : muted, shadow, 3 * W / 4, 2);
}

void ui::draw_menu(PicoGraphics &g, const Menu &m, LinkState link, const Colour &bg)
{
  const Colour fg = palette::text_on(bg);
  const Colour shadow = palette::shadow_on(bg);
  const Colour muted = palette::lerp(fg, bg, 0.4f);
  const Colour bar = palette::lerp(bg, fg, 0.16f);
  const Colour gold = palette::GOLD;

  pen(g, bg);
  g.clear();

  Menu::Item sel = (Menu::Item)m.selected();
  if (m.editing())
  {
    label(g, "+", true, true, fg, shadow);
    label(g, "-", true, false, fg, shadow);
    label(g, "Save", false, true, fg, shadow);
    label(g, "Cancel", false, false, fg, shadow);
  }
  else
  {
    label(g, "Up", true, true, fg, shadow);
    label(g, "Down", true, false, fg, shadow);
    label(g, Menu::changeable(sel) ? "Change" : "", false, true, fg, shadow);
    label(g, "Back", false, false, fg, shadow);
  }
  g.set_font(&font8);
  text_centre(g, "Settings", LABEL_TOP_Y, 2, muted, shadow, W / 2, 1);

  // Five rows at a time, scrolled to keep the selection in view
  const int rows = 5, row_h = 26, top = 30;
  int first = m.selected() - 2;
  if (first < 0)
    first = 0;
  if (first > Menu::COUNT - rows)
    first = Menu::COUNT - rows;
  char val[24];
  for (int r = 0; r < rows; ++r)
  {
    Menu::Item it = (Menu::Item)(first + r);
    int y = top + r * row_h;
    bool is_sel = it == sel;
    if (is_sel)
    {
      pen(g, bar);
      g.rectangle(pimoroni::Rect(4, y - 2, W - 8, row_h - 4));
    }
    const Colour &row_bg = is_sel ? bar : bg;
    g.set_font(&font8);
    text(g, Menu::name(it), 14, y + 3, 2, is_sel ? fg : muted, shadow, is_sel ? 1 : 0);
    m.value(it, val, sizeof(val), link);
    if (is_sel && m.editing())
    {
      // "< value >" in gold while it's being changed
      int vw = deg_width(g, val);
      int vx = W - 14 - 14 - vw;
      text(g, "<", vx - 16, y + 3, 2, gold, shadow, 0);
      deg_text(g, val, vx, y + 3, gold, shadow, row_bg, 0);
      text(g, ">", W - 14 - 10, y + 3, 2, gold, shadow, 0);
    }
    else
      deg_text(g, val, W - 14 - deg_width(g, val), y + 3, is_sel ? fg : muted, shadow, row_bg, 0);
  }
  // little arrows when there's more above or below
  pen(g, muted);
  if (first > 0)
    g.triangle(Point(W / 2 - 5, top - 3), Point(W / 2 + 5, top - 3), Point(W / 2, top - 8));
  if (first + rows < Menu::COUNT)
  {
    int y = top + rows * row_h - 2;
    g.triangle(Point(W / 2 - 5, y), Point(W / 2 + 5, y), Point(W / 2, y + 5));
  }

  // Description of the selected setting, in plain English
  std::string lines[2];
  int n = wrap(g, m.description(sel, link), W - 24, lines, 2);
  for (int i = 0; i < n; ++i)
    text_centre(g, lines[i], 168 + i * 20, 2, fg, shadow, W / 2, 1);
}
