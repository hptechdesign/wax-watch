// Settings kept in flash so they survive unplugging.
#pragma once

struct Settings
{
  float setpoint; // pour temperature, degrees C
};

namespace settings
{
  // Load saved settings, or defaults if none are saved / they fail their check.
  Settings load();

  // Save settings. Erases one flash sector, so call only when something changed.
  void save(const Settings &s);
}
