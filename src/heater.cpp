#include "heater.hpp"
#include "config.hpp"

#include <cmath>

void Heater::enable(uint32_t now_ms)
{
  if (enabled_)
    return;
  enabled_ = true;
  enabled_since_ = now_ms;
  window_start_ = now_ms;
  integral_ = 0;
  hold_ended_ = false;
  full_ = false;
}

void Heater::disable()
{
  enabled_ = false;
  on_ = false;
  target_ = 0;
  duty_ = 0;
  full_ = false;
}

Event Heater::update(bool valid, float t, float rate, Stage stage, uint32_t stage_since_ms,
                     const Settings &s, uint32_t now_ms)
{
  float dt_min = last_ms_ ? (now_ms - last_ms_) / 60000.0f : 0;
  last_ms_ = now_ms;

  // Very hot is worth a warning whether or not we control the hob
  if (valid && t >= cfg::OVERHEAT_TEMP)
  {
    bool was = enabled_;
    disable();
    if (was || overheat_warned_ms_ == 0 || now_ms - overheat_warned_ms_ > 10 * 60000u)
    {
      overheat_warned_ms_ = now_ms ? now_ms : 1;
      return Event::Overheat;
    }
    return Event::None;
  }

  if (s.hob_mode == HobMode::Off || !enabled_)
  {
    disable();
    return Event::None;
  }

  // Probe lost: off at once, and give up after a while
  if (!valid)
  {
    on_ = false;
    if (!invalid_since_)
      invalid_since_ = now_ms ? now_ms : 1;
    else if (now_ms - invalid_since_ >= cfg::PROBE_LOST_MS)
    {
      disable();
      return Event::CheckProbe;
    }
    return Event::None;
  }
  invalid_since_ = 0;

  if (now_ms - enabled_since_ >= cfg::HOB_SESSION_MAX_MS)
  {
    disable();
    return Event::HeatTimeout;
  }

  // What to aim for in this step
  Event ev = Event::None;
  switch (stage)
  {
  case Stage::Heating:
  case Stage::AddFragrance:
  case Stage::Stirring:
    target_ = s.melt_temp;
    hold_ended_ = false;
    break;
  case Stage::Cooling:
    target_ = 0;
    break;
  case Stage::Pour:
    if (s.hob_mode == HobMode::HeatHold && !hold_ended_)
    {
      if (now_ms - stage_since_ms >= (uint32_t)s.hold_max_min * 60000u)
      {
        hold_ended_ = true;
        target_ = 0;
        ev = Event::HoldEnded;
      }
      else
        target_ = s.pour_temp;
    }
    else
      target_ = 0;
    break;
  }

  // Duty (0..1) from how far below the target we are, eased off as the
  // temperature climbs quickly (a water bath keeps rising after the hob goes off)
  if (target_ <= 0)
  {
    duty_ = 0;
    integral_ = 0;
  }
  else
  {
    float err = target_ - t;
    if (err >= cfg::HOB_FULL_ON_BELOW)
    {
      duty_ = 1;
      integral_ = 0;
    }
    else
    {
      if (std::fabs(err) < 3.0f)
      {
        integral_ += cfg::HOB_KI * err * dt_min;
        integral_ = std::fmax(0.0f, std::fmin(cfg::HOB_I_MAX, integral_));
      }
      duty_ = cfg::HOB_KP * err - cfg::HOB_KD * std::fmax(0.0f, rate) + integral_;
      duty_ = std::fmax(0.0f, std::fmin(1.0f, duty_));
    }
  }

  // Time-proportioning within each window, never switching faster than the
  // relay should
  if (now_ms - window_start_ >= cfg::HOB_WINDOW_MS)
    window_start_ = now_ms;
  bool want = (now_ms - window_start_) < (uint32_t)(duty_ * cfg::HOB_WINDOW_MS);
  if (duty_ <= 0)
    want = false;
  if (want != on_)
  {
    bool forced_off = duty_ <= 0; // always allowed to turn off when nothing is wanted
    if (forced_off || now_ms - last_switch_ >= cfg::HOB_MIN_SWITCH_MS)
    {
      on_ = want;
      last_switch_ = now_ms;
    }
  }

  // Stall check: full heat for a long time with hardly any rise
  if (duty_ >= 0.99f)
  {
    if (!full_)
    {
      full_ = true;
      full_since_ = now_ms;
      full_start_temp_ = t;
    }
    else if (t - full_start_temp_ >= cfg::HOB_STALL_RISE)
    {
      full_since_ = now_ms; // rising fine: restart the check
      full_start_temp_ = t;
    }
    else if (now_ms - full_since_ >= cfg::HOB_STALL_MS)
    {
      disable();
      return Event::CheckProbe;
    }
  }
  else
    full_ = false;

  return ev;
}
