// The working screens: the main temperature screen and the settings menu.
// Pure drawing: the app decides what to show. In text, '^' draws a degree sign.
#pragma once

#include <cstdint>

#include "libraries/pico_graphics/pico_graphics.hpp"
#include "linkstate.hpp"
#include "menu.hpp"
#include "palette.hpp"

namespace ui
{
  struct MainView
  {
    bool probe_ok;
    float celsius; // smoothed for display
    Colour bg;
    bool alerting;
    int step; // 0-4: heating, add fragrance, stirring, cooling, pour

    char line1[40]; // under the temperature
    char line2[40];
    const char *a_label; // what A does in this step (nullptr = nothing)

    uint32_t timer_ms; // manual timer (B tap start/stop, B hold reset)
    bool timer_running;
    bool timer_started;

    char panel_caption[16]; // right-hand panel, e.g. "Pour in" / "06:00"
    char panel_value[16];
    bool panel_active;
  };

  void draw_main(pimoroni::PicoGraphics &g, const MainView &v);
  void draw_menu(pimoroni::PicoGraphics &g, const Menu &m, LinkState link, const Colour &bg);

  // "mm:ss", or "h:mm:ss" from an hour
  void format_time(char *buf, int len, uint32_t ms);
}
