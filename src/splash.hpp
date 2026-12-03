// Start-up animation: a candle lights, the flame flickers, the title fades in,
// then everything fades to the first main-screen colour.
#pragma once

#include <cstdint>

#include "libraries/pico_graphics/pico_graphics.hpp"
#include "palette.hpp"

namespace splash
{
  // t_ms: time since the animation started (0 .. cfg::SPLASH_MS)
  // fade_to: background colour of the screen that follows
  void draw(pimoroni::PicoGraphics &g, uint32_t t_ms, const Colour &fade_to);
}
