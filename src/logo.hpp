// Holme Valley Hygge logo: a hill-and-wave line over a row of pine trees,
// optionally inside the round badge with its maroon ring.
#pragma once

#include "libraries/pico_graphics/pico_graphics.hpp"
#include "palette.hpp"

namespace logo
{
  const Colour MAROON{112, 50, 60};
  const Colour BADGE{250, 246, 238};
  const Colour INK{38, 30, 30};
  const Colour PINE{30, 58, 42};

  // The mark alone (hills and trees). half_w: half its width in pixels.
  // (cx, cy) is the middle of the mark. ink and tree colours are passed so the
  // caller can fade them.
  void mark(pimoroni::PicoGraphics &g, int cx, int cy, float half_w,
            const Colour &ink, const Colour &tree);

  // The round badge: ring, white disc and the mark inside it.
  // fade(c) maps every colour, so the badge can fade in and out.
  template <typename F>
  void badge(pimoroni::PicoGraphics &g, int cx, int cy, int r, F fade);
}

#include "draw.hpp"

template <typename F>
void logo::badge(pimoroni::PicoGraphics &g, int cx, int cy, int r, F fade)
{
  int ring = r / 10 + 1;
  draw::pen(g, fade(MAROON));
  g.circle(pimoroni::Point(cx, cy), r);
  draw::pen(g, fade(BADGE));
  g.circle(pimoroni::Point(cx, cy), r - ring);
  float half_w = (r - ring) * 0.78f;
  // the mark runs from 0.75 above to 0.35 below its middle; centre it vertically
  mark(g, cx, cy + (int)(0.2f * half_w), half_w, fade(INK), fade(PINE));
}
