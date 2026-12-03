// The steps of making a batch of candles, worked out from the temperature:
//
//   1 Heating        until the wax reaches the melt temperature
//   2 Add fragrance  alert; waits for "Fragrance in" (A)
//   3 Stirring       countdown (stir time), then "heat off"
//   4 Cooling        "get ready" alert a few degrees above the pour temperature
//   5 Pour           alert at the pour temperature; "too cool" if it drops further
//
// Turned on mid-batch while the wax is cooling, it jumps to Cooling. Once the
// wax drops below cfg::SOLID_TEMP the batch is over and it starts again at
// Heating. "New batch" (X hold) also starts again.
//
// No hardware here: it runs in the PC preview too.
#pragma once

#include <cstdint>

#include "settings.hpp"

enum class Stage : uint8_t
{
  Heating,
  AddFragrance,
  Stirring,
  Cooling,
  Pour,
};

// Things worth telling Grace about (on screen, and on her phone)
enum class Event : uint8_t
{
  None,
  Melted,     // add the fragrance
  StirDone,   // stop stirring, heat off
  GetReady,   // a few degrees above the pour temperature
  PourNow,    // at the pour temperature
  TooCool,    // dropped below the pour temperature
  HoldEnded,  // hob stopped holding the pour temperature
  Overheat,   // very hot: hob off
  CheckProbe, // heating isn't raising the temperature: probe out of the wax?
  HeatTimeout // heating ran too long and switched itself off
};

const char *stage_name(Stage s);   // e.g. "cooling" (for Home Assistant)
const char *event_name(Event e);   // e.g. "pour_now"

class Batch
{
public:
  // valid: a good probe reading; rate in degrees/min (smoothed).
  // hob_heating: the hob is being driven (so a fall isn't natural cooling).
  // Returns an event when one happens this update.
  Event update(bool valid, float celsius, float rate_per_min, const Settings &s,
               bool hob_heating, uint32_t now_ms);

  void fragrance_in(uint32_t now_ms); // A in the Add fragrance step
  void stir_done(uint32_t now_ms);    // A while stirring: finish early
  void restart();                     // New batch

  Stage stage() const { return stage_; }
  uint32_t stage_since_ms() const { return since_ms_; }
  uint32_t stir_left_ms(const Settings &s, uint32_t now_ms) const;
  bool too_cool() const { return too_cool_; }

  // Estimated minutes until the next target (melt when heating, pour when
  // cooling), or a negative number if there's no sensible estimate.
  float minutes_to_target(float celsius, float rate_per_min, const Settings &s) const;

private:
  void go(Stage s, uint32_t now_ms);

  Stage stage_ = Stage::Heating;
  uint32_t since_ms_ = 0;
  bool ready_sent_ = false;
  bool too_cool_ = false;
  bool pending_stir_done_ = false;
  uint32_t cooling_since_ms_ = 0; // for spotting a mid-batch start
  bool cooling_seen_ = false;
};
