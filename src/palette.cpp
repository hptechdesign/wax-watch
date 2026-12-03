#include "palette.hpp"
#include "config.hpp"

#include <cmath>

namespace
{
  uint8_t to8(float v)
  {
    if (v < 0)
      return 0;
    if (v > 255)
      return 255;
    return (uint8_t)(v + 0.5f);
  }

  struct Stop
  {
    float at; // 0 = cold, 1 = setpoint
    Colour c;
  };

  // Below the setpoint: 0 = cfg::COLD_TEMP, 1 = setpoint
  const Stop BELOW[] = {
      {0.00f, {38, 36, 86}},    // deep indigo
      {0.25f, {44, 78, 132}},   // dusk blue
      {0.45f, {34, 118, 122}},  // teal
      {0.62f, {104, 146, 104}}, // sage
      {0.78f, {196, 158, 76}},  // honey
      {0.90f, {232, 150, 92}},  // apricot
      {1.00f, {246, 186, 84}},  // candle gold
  };

  // Above the setpoint: 0 = setpoint, 1 = setpoint + hot_span (the melt temperature)
  const Stop ABOVE[] = {
      {0.00f, {246, 186, 84}}, // candle gold
      {0.30f, {232, 112, 82}}, // coral
      {0.65f, {184, 58, 82}},  // rose
      {1.00f, {112, 28, 64}},  // deep plum
  };

  template <int N>
  Colour sample(const Stop (&stops)[N], float t)
  {
    if (t <= stops[0].at)
      return stops[0].c;
    for (int i = 1; i < N; ++i)
    {
      if (t <= stops[i].at)
      {
        float f = (t - stops[i - 1].at) / (stops[i].at - stops[i - 1].at);
        // smoothstep for softer blends between stops
        f = f * f * (3.0f - 2.0f * f);
        return palette::lerp(stops[i - 1].c, stops[i].c, f);
      }
    }
    return stops[N - 1].c;
  }

  float luminance(const Colour &c) { return 0.299f * c.r + 0.587f * c.g + 0.114f * c.b; }
}

uint8_t Colour::r8() const { return to8(r); }
uint8_t Colour::g8() const { return to8(g); }
uint8_t Colour::b8() const { return to8(b); }

const Colour palette::GOLD{246, 186, 84};
const Colour palette::CREAM{255, 244, 214};
const Colour palette::NIGHT{18, 12, 22};
const Colour palette::NO_PROBE{70, 70, 78};

Colour palette::lerp(const Colour &a, const Colour &b, float t)
{
  return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t};
}

Colour palette::for_temperature(float celsius, float setpoint, float hot_span)
{
  if (celsius <= setpoint)
  {
    float span = setpoint - cfg::COLD_TEMP;
    float t = span > 1.0f ? (celsius - cfg::COLD_TEMP) / span : 1.0f;
    return sample(BELOW, t);
  }
  return sample(ABOVE, (celsius - setpoint) / (hot_span > 1.0f ? hot_span : 1.0f));
}

Colour palette::text_on(const Colour &bg)
{
  return luminance(bg) > 170.0f ? Colour{48, 28, 20} : Colour{255, 250, 240};
}

Colour palette::shadow_on(const Colour &bg)
{
  // a darker shade of the background, for a soft drop shadow
  return luminance(bg) > 170.0f ? lerp(bg, Colour{255, 255, 255}, 0.35f) : lerp(bg, Colour{0, 0, 0}, 0.55f);
}

const Colour &ColourFader::step(const Colour &target, float rate)
{
  current_ = palette::lerp(current_, target, rate);
  return current_;
}
