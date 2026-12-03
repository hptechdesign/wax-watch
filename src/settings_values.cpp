// Defaults and limits for the settings (no hardware here, so the PC preview
// can use it too).
#include "settings.hpp"
#include "config.hpp"

#include <cmath>

Settings Settings::defaults()
{
  return Settings{cfg::MELT_DEFAULT, cfg::POUR_DEFAULT, cfg::READY_DEFAULT, cfg::STIR_DEFAULT,
                  true, HobMode::Off, cfg::HOLD_DEFAULT};
}

namespace
{
  float clampf(float v, float lo, float hi, float fallback)
  {
    if (std::isnan(v))
      return fallback;
    return v < lo ? lo : (v > hi ? hi : v);
  }
  int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
}

void Settings::clamp()
{
  melt_temp = std::round(clampf(melt_temp, cfg::MELT_MIN, cfg::MELT_MAX, cfg::MELT_DEFAULT));
  pour_temp = std::round(clampf(pour_temp, cfg::POUR_MIN, melt_temp - cfg::POUR_BELOW_MELT, cfg::POUR_DEFAULT));
  ready_offset = clampi(ready_offset, 0, cfg::READY_MAX);
  stir_min = clampi(stir_min, 0, cfg::STIR_MAX);
  if ((uint8_t)hob_mode > (uint8_t)HobMode::HeatHold)
    hob_mode = HobMode::Off;
  hold_max_min = clampi(hold_max_min, cfg::HOLD_MIN, cfg::HOLD_MAX);
}
