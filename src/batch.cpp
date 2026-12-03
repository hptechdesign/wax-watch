#include "batch.hpp"
#include "config.hpp"

#include <cmath>

const char *stage_name(Stage s)
{
  switch (s)
  {
  case Stage::Heating: return "heating";
  case Stage::AddFragrance: return "add_fragrance";
  case Stage::Stirring: return "stirring";
  case Stage::Cooling: return "cooling";
  case Stage::Pour: return "pour";
  }
  return "?";
}

const char *event_name(Event e)
{
  switch (e)
  {
  case Event::None: return "none";
  case Event::Melted: return "melted";
  case Event::StirDone: return "stir_done";
  case Event::GetReady: return "get_ready";
  case Event::PourNow: return "pour_now";
  case Event::TooCool: return "too_cool";
  case Event::HoldEnded: return "hold_ended";
  case Event::Overheat: return "overheat";
  case Event::CheckProbe: return "check_probe";
  case Event::HeatTimeout: return "heat_timeout";
  }
  return "?";
}

void Batch::go(Stage s, uint32_t now_ms)
{
  stage_ = s;
  since_ms_ = now_ms;
  if (s == Stage::Heating || s == Stage::Cooling)
    too_cool_ = false;
  if (s == Stage::Heating)
    ready_sent_ = false;
  cooling_seen_ = false;
}

void Batch::restart()
{
  stage_ = Stage::Heating;
  ready_sent_ = false;
  too_cool_ = false;
  cooling_seen_ = false;
  pending_stir_done_ = false;
}

void Batch::fragrance_in(uint32_t now_ms)
{
  if (stage_ == Stage::AddFragrance)
    go(Stage::Stirring, now_ms);
}

void Batch::stir_done(uint32_t now_ms)
{
  if (stage_ == Stage::Stirring)
    pending_stir_done_ = true;
  (void)now_ms;
}

uint32_t Batch::stir_left_ms(const Settings &s, uint32_t now_ms) const
{
  if (stage_ != Stage::Stirring)
    return 0;
  uint32_t total = (uint32_t)s.stir_min * 60000u, gone = now_ms - since_ms_;
  return gone >= total ? 0 : total - gone;
}

Event Batch::update(bool valid, float t, float rate, const Settings &s, bool hob_heating, uint32_t now_ms)
{
  // Stirring is timed, so it finishes even without a reading
  if (stage_ == Stage::Stirring && (pending_stir_done_ || stir_left_ms(s, now_ms) == 0))
  {
    pending_stir_done_ = false;
    go(Stage::Cooling, now_ms);
    return Event::StirDone;
  }
  if (!valid)
    return Event::None;

  const float melt = s.melt_temp, pour = s.pour_temp;

  // Back to the start once the wax has gone solid (a new batch next time)
  if (stage_ != Stage::Heating && t < cfg::SOLID_TEMP)
  {
    go(Stage::Heating, now_ms);
    return Event::None;
  }

  switch (stage_)
  {
  case Stage::Heating:
    if (t >= melt - cfg::AT_TEMP_BAND)
    {
      go(Stage::AddFragrance, now_ms);
      return Event::Melted;
    }
    // Hot and cooling naturally: started mid-batch, or heating stopped short
    // of the melt temperature. Skip ahead to Cooling.
    if (!hob_heating && t > pour + cfg::AT_TEMP_BAND + 2.0f && rate <= cfg::COOLING_RATE)
    {
      if (!cooling_seen_)
      {
        cooling_seen_ = true;
        cooling_since_ms_ = now_ms;
      }
      else if (now_ms - cooling_since_ms_ >= cfg::COOLING_CONFIRM_MS)
      {
        go(Stage::Cooling, now_ms);
        ready_sent_ = s.ready_offset == 0 || t <= pour + s.ready_offset;
      }
    }
    else
      cooling_seen_ = false;
    break;

  case Stage::AddFragrance:
    // Cooled well below the melt temperature without "Fragrance in": she has
    // moved on (perhaps unscented), so follow along.
    if (t < melt - cfg::MOVED_ON_BELOW)
      go(Stage::Cooling, now_ms);
    break;

  case Stage::Stirring:
    break;

  case Stage::Cooling:
    if (t <= pour + cfg::AT_TEMP_BAND)
    {
      go(Stage::Pour, now_ms);
      return Event::PourNow;
    }
    if (!ready_sent_ && s.ready_offset > 0 && t <= pour + s.ready_offset)
    {
      ready_sent_ = true;
      return Event::GetReady;
    }
    break;

  case Stage::Pour:
    if (!too_cool_ && t < pour - cfg::TOO_COOL_BELOW)
    {
      too_cool_ = true;
      return Event::TooCool;
    }
    if (too_cool_ && t >= pour)
      too_cool_ = false; // warmed back up
    break;
  }
  return Event::None;
}

float Batch::minutes_to_target(float t, float rate, const Settings &s) const
{
  switch (stage_)
  {
  case Stage::Heating:
  {
    float to_go = s.melt_temp - cfg::AT_TEMP_BAND - t;
    if (to_go <= 0 || rate < 0.3f)
      return -1;
    return to_go / rate;
  }
  case Stage::Cooling:
  case Stage::AddFragrance:
  case Stage::Stirring:
  {
    // Newton's law of cooling: the rate falls as the wax nears room
    // temperature, so a straight line would be too hopeful.
    float target = s.pour_temp + cfg::AT_TEMP_BAND, room = cfg::ROOM_TEMP;
    if (t <= target || rate > -0.2f || t - room < 1.0f)
      return -1;
    float k = -rate / (t - room); // per minute
    return std::log((t - room) / (target - room)) / k;
  }
  case Stage::Pour:
    return -1;
  }
  return -1;
}
