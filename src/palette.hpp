// Colours: a warm, calm scale from cool indigo (cold) through teal, sage and
// honey to candle gold at the setpoint, then coral and deep rose if too hot.
#pragma once

#include <cstdint>

struct Colour
{
  float r, g, b; // 0-255

  uint8_t r8() const;
  uint8_t g8() const;
  uint8_t b8() const;
};

namespace palette
{
  Colour lerp(const Colour &a, const Colour &b, float t);

  // Background colour for a temperature, relative to the setpoint (the pour
  // temperature). The "hot" colours reach their deepest at setpoint + hot_span.
  Colour for_temperature(float celsius, float setpoint, float hot_span);

  // Readable text colour on top of a background.
  Colour text_on(const Colour &bg);
  Colour shadow_on(const Colour &bg);

  extern const Colour GOLD;  // at temperature
  extern const Colour CREAM; // alarm flash
  extern const Colour NIGHT; // splash background
  extern const Colour NO_PROBE;
}

// Moves a colour smoothly towards a target, a little each frame.
class ColourFader
{
public:
  explicit ColourFader(const Colour &start) : current_(start) {}
  const Colour &step(const Colour &target, float rate);
  void jump(const Colour &c) { current_ = c; }
  const Colour &current() const { return current_; }

private:
  Colour current_;
};
