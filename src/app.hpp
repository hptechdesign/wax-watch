// The Wax Watch itself: screens, timers, alarm and settings, driven by time,
// button gestures and temperature readings. No hardware here (main.cpp does
// that), so the whole app also runs in the PC preview.
//
// Later, hotplate control (PID + relay) can slot in here: it would read the
// same temperature and setpoint and drive an output in update().
#pragma once

#include <cstdint>

#include "libraries/pico_graphics/pico_graphics.hpp"

#include "alarm.hpp"
#include "buttons.hpp"
#include "palette.hpp"
#include "settings.hpp"
#include "stopwatch.hpp"

class App
{
public:
  App(const Settings &s, uint32_t now_ms);

  void update(uint32_t now_ms, const ButtonEvents &ev, bool probe_ok, float celsius, bool new_reading);
  void draw(pimoroni::PicoGraphics &g);

  // Outputs for main.cpp
  Colour led() const;     // RGB LED colour (black = off)
  bool buzzer() const;    // buzzer on this frame
  bool take_settings_to_save(Settings &out); // true once after a change

private:
  enum class Mode { Splash, Main, Setpoint };

  void update_main(const ButtonEvents &ev);
  void update_setpoint(const ButtonEvents &ev);
  void leave_setpoint(bool keep);
  const char *status_text();
  bool flash_on() const;

  Mode mode_ = Mode::Splash;
  uint32_t now_ = 0;
  uint32_t mode_since_ = 0;

  Settings settings_;
  bool save_pending_ = false;
  float edit_setpoint_ = 0;
  uint32_t last_input_ = 0;

  bool probe_ok_ = false;
  float celsius_ = 0;
  float shown_ = 0;         // eased value for the display
  float rate_per_min_ = 0;  // smoothed rate of change
  float last_reading_ = 0;
  uint32_t last_reading_ms_ = 0;
  bool have_reading_ = false;

  Alarm alarm_;
  Stopwatch timer_; // manual
  Stopwatch hot_;   // at or above setpoint
  ColourFader bg_{palette::NIGHT};
  char status_[40] = "";
};
