// Hob control: decides whether the hob should be on, for Home Assistant to
// switch the smart plug. Nothing happens unless the "Hob control" setting is
// on AND Grace has pressed "Heat on" for this batch.
//
//   Heating, Add fragrance, Stirring -> hold the melt temperature
//   Cooling                          -> off (let it cool naturally)
//   Pour                             -> "Heat + hold" only: hold the pour
//                                       temperature, for up to the hold time
//
// Safety: off if the probe is lost, at cfg::OVERHEAT_TEMP, if full heat isn't
// raising the temperature (probe out of the wax?), and after
// cfg::HOB_SESSION_MAX_MS. Any of these also turns "Heat on" off again.
// Home Assistant separately turns the plug off if Wax Watch goes quiet.
//
// No hardware here: it runs in the PC preview too.
#pragma once

#include <cstdint>

#include "batch.hpp"
#include "settings.hpp"

class Heater
{
public:
  // Returns a safety event if one tripped this update.
  Event update(bool valid, float celsius, float rate_per_min, Stage stage,
               uint32_t stage_since_ms, const Settings &s, uint32_t now_ms);

  void enable(uint32_t now_ms); // "Heat on"
  void disable();               // "Heat off" / New batch

  bool enabled() const { return enabled_; }
  bool on() const { return on_; }                // the hob should be on now
  bool holding() const { return target_ > 0; }   // has a target right now
  float target() const { return target_; }
  float duty() const { return duty_; }

private:
  bool enabled_ = false;
  bool on_ = false;
  float target_ = 0;
  float duty_ = 0;
  float integral_ = 0;
  uint32_t window_start_ = 0;
  uint32_t last_switch_ = 0;
  uint32_t last_ms_ = 0;
  uint32_t enabled_since_ = 0;
  uint32_t invalid_since_ = 0;
  bool hold_ended_ = false;
  uint32_t overheat_warned_ms_ = 0;
  // stall check: full heat with no temperature rise
  uint32_t full_since_ = 0;
  float full_start_temp_ = 0;
  bool full_ = false;
};
