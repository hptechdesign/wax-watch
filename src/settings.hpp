// Settings Grace can change in the menu, kept in flash so they survive unplugging.
#pragma once

#include <cstdint>

enum class HobMode : uint8_t
{
  Off = 0,      // Wax Watch never switches the hob
  Heat = 1,     // heats to the melt temperature after "Heat on"
  HeatHold = 2, // as Heat, then also holds the pour temperature
};

struct Settings
{
  float melt_temp;      // melt / add-fragrance temperature, degrees C
  float pour_temp;      // pour temperature, degrees C
  int ready_offset;     // "get ready" alert this many degrees above pour (0 = off)
  int stir_min;         // stir countdown, minutes (0 = none)
  bool phone_alerts;    // send alerts through Home Assistant
  HobMode hob_mode;
  int hold_max_min;     // hold the pour temperature for up to this long

  static Settings defaults();
  void clamp(); // force every value into its allowed range
};

namespace settings
{
  // Load saved settings, or defaults if none are saved / they fail their check.
  // Settings saved by version 2.x (pour temperature only) are kept.
  Settings load();

  // Save settings. Erases one flash sector, so call only when something changed.
  void save(const Settings &s);
}
