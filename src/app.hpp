// The Wax Watch itself: the batch steps, alerts, hob control, timer, menu and
// screens, driven by time, button gestures and temperature readings. No
// hardware here (main.cpp does that, and link.cpp talks to Home Assistant),
// so the whole app also runs in the PC preview.
#pragma once

#include <cstdint>

#include "libraries/pico_graphics/pico_graphics.hpp"

#include "batch.hpp"
#include "buttons.hpp"
#include "heater.hpp"
#include "linkstate.hpp"
#include "menu.hpp"
#include "palette.hpp"
#include "settings.hpp"
#include "stopwatch.hpp"

class App
{
public:
  App(const Settings &s, uint32_t now_ms);

  void update(uint32_t now_ms, const ButtonEvents &ev, bool probe_ok, float celsius,
              bool new_reading, LinkState link);
  void draw(pimoroni::PicoGraphics &g);

  // Outputs for main.cpp
  Colour led() const;                        // RGB LED colour (black = off)
  bool take_settings_to_save(Settings &out); // true once after a change
  bool take_message(char *buf, int len);     // next JSON message for Home Assistant

private:
  enum class Mode { Splash, Main, Menu };

  void update_main(const ButtonEvents &ev);
  void raise(Event e);
  void queue(const char *type, Event e);
  const char *a_label() const;
  void status_lines(char *line1, int len1, char *line2, int len2) const;
  void message_text(Event e, char *buf, int len) const;
  bool flash_on() const;
  bool valid() const { return probe_ok_ && have_reading_; }

  Mode mode_ = Mode::Splash;
  uint32_t now_ = 0;
  uint32_t mode_since_ = 0;
  uint32_t ignore_taps_until_ = 0;
  LinkState link_ = LinkState::NotSetUp;

  Settings settings_;
  bool save_pending_ = false;
  Menu menu_;

  bool probe_ok_ = false;
  float celsius_ = 0;
  float shown_ = 0;         // eased value for the display
  float rate_per_min_ = 0;  // smoothed rate of change
  float last_reading_ = 0;
  uint32_t last_reading_ms_ = 0;
  bool have_reading_ = false;

  Batch batch_;
  Heater heater_;
  Stopwatch timer_;

  // The current alert (screen flash, and a phone message)
  Event alert_ = Event::None;
  bool alerting_ = false;
  uint32_t alert_started_ = 0;

  // Messages waiting for Home Assistant
  static constexpr int OUTBOX = 4;
  char outbox_[OUTBOX][360];
  int out_head_ = 0, out_count_ = 0;
  uint32_t last_status_ = 0;
  bool last_hob_on_ = false;

  ColourFader bg_{palette::NIGHT};
};
