// The two working screens: the main temperature screen and the hidden
// setpoint screen. Pure drawing: the app decides what to show.
#pragma once

#include <cstdint>

#include "libraries/pico_graphics/pico_graphics.hpp"
#include "palette.hpp"

namespace ui
{
  struct MainView
  {
    bool probe_ok;
    float celsius; // smoothed for display
    float setpoint;
    Colour bg;
    const char *status; // line under the temperature
    bool alerting;

    uint32_t timer_ms; // manual timer (A start/stop, B hold to reset)
    bool timer_running;
    bool timer_started;

    uint32_t hot_ms; // time at or above the setpoint (X hold to reset)
    bool hot_running;
  };

  struct SetpointView
  {
    float setpoint;
    float saved_setpoint;
    Colour bg;
  };

  void draw_main(pimoroni::PicoGraphics &g, const MainView &v);
  void draw_setpoint(pimoroni::PicoGraphics &g, const SetpointView &v);

  // "mm:ss", or "h:mm:ss" from an hour
  void format_time(char *buf, int len, uint32_t ms);
}
