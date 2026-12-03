// Wax Watch: all the numbers you might want to tweak, in one place.
// Settings Grace can change on the device (temperatures, stir time, hob
// control...) are in settings.hpp; these are their defaults and limits.
#pragma once

#include <cstdint>

namespace cfg
{
  constexpr const char *VERSION = "3.0";

  // ---- Hardware pins -------------------------------------------------------
  // Pico Display 2.0 uses GP6-8 (RGB LED), GP12-15 (buttons A, B, X, Y) and
  // GP16-20 (screen). The DS18B20 probe is on GP2. The Pico W's Wi-Fi chip
  // uses GP23-25 and GP29 internally.
  constexpr unsigned TEMP_SENSOR_PIN = 2;

  // ---- Setting defaults and limits (degrees C / minutes) --------------------
  constexpr float MELT_DEFAULT = 85.0f; // melt / add-fragrance temperature
  constexpr float MELT_MIN = 60.0f, MELT_MAX = 95.0f;
  constexpr float POUR_DEFAULT = 62.0f; // pour temperature
  constexpr float POUR_MIN = 40.0f;
  constexpr float POUR_BELOW_MELT = 5.0f; // pour must be at least this far below melt
  constexpr int READY_DEFAULT = 3;        // "get ready" alert, degrees above pour (0 = off)
  constexpr int READY_MAX = 10;
  constexpr int STIR_DEFAULT = 2; // stir countdown, minutes (0 = none)
  constexpr int STIR_MAX = 10;
  constexpr int HOLD_DEFAULT = 30; // hold the pour temperature for up to this long
  constexpr int HOLD_MIN = 10, HOLD_MAX = 120, HOLD_STEP = 10;

  // ---- Steps ---------------------------------------------------------------
  constexpr float AT_TEMP_BAND = 1.0f;     // "reached" means within this of a target
  constexpr float MOVED_ON_BELOW = 6.0f;   // fragrance step skipped if it cools this far below melt
  constexpr float TOO_COOL_BELOW = 3.0f;   // "too cool" this far below the pour temperature
  constexpr float SOLID_TEMP = 40.0f;      // below this the batch is over: start afresh
  constexpr float ROOM_TEMP = 20.0f;       // assumed room temperature for cooling estimates
  constexpr float COOLING_RATE = -0.5f;    // degrees/min that counts as "cooling" when starting mid-batch
  constexpr uint32_t COOLING_CONFIRM_MS = 30000;
  constexpr float OVERHEAT_TEMP = 95.0f;   // warning, and the hob is switched off

  // ---- Hob control (through a smart plug in Home Assistant) -----------------
  // Time-proportioning: in each window the hob is on for (duty x window).
  // A smart plug's relay should not click every few seconds, and a water bath
  // reacts slowly anyway. These gains are a starting point, not tuned yet.
  constexpr uint32_t HOB_WINDOW_MS = 60000;
  constexpr uint32_t HOB_MIN_SWITCH_MS = 10000; // shortest on or off spell
  constexpr float HOB_FULL_ON_BELOW = 8.0f;     // full power when this far below target
  constexpr float HOB_KP = 0.25f;               // duty per degree below target
  constexpr float HOB_KD = 0.30f;               // duty taken off per degree/min of rise
  constexpr float HOB_KI = 0.02f;               // duty per degree-minute (near target only)
  constexpr float HOB_I_MAX = 0.5f;
  constexpr uint32_t HOB_STALL_MS = 15 * 60000; // full heat this long with < HOB_STALL_RISE...
  constexpr float HOB_STALL_RISE = 1.0f;        // ...degrees of rise: "check the probe"
  constexpr uint32_t HOB_SESSION_MAX_MS = 3 * 3600000u; // heating switches itself off after this
  constexpr uint32_t PROBE_LOST_MS = 10000;     // heating stops if the probe is lost this long

  // ---- Colours -------------------------------------------------------------
  constexpr float COLD_TEMP = 20.0f; // bottom of the colour scale

  // ---- Wi-Fi / Home Assistant ----------------------------------------------
  constexpr uint32_t STATUS_EVERY_MS = 15000;     // send a status update this often
  constexpr uint32_t STATUS_EVERY_HOB_MS = 10000; // ...or this often while hob control is on
  constexpr uint32_t HA_OK_FOR_MS = 45000;        // "HA OK" if a message got through this recently
  constexpr uint32_t WIFI_RETRY_MS = 30000;
  constexpr uint32_t HTTP_TIMEOUT_MS = 5000;

  // ---- Timing --------------------------------------------------------------
  constexpr uint32_t FRAME_MS = 33;              // ~30 frames per second
  constexpr uint32_t WATCHDOG_TIMEOUT_MS = 3000; // restart if frozen this long
  constexpr uint32_t SPLASH_MS = 6000;           // start-up animation length (logo, then candle)
  constexpr uint32_t SENSOR_CONVERSION_MS = 800; // DS18B20 12-bit takes 750 ms
  constexpr uint32_t SENSOR_RETRY_MS = 2000;     // look for a missing probe this often
  constexpr uint32_t ALARM_MAX_MS = 60000;       // stop flashing after a minute anyway
  constexpr uint32_t HOLD_MS = 1000;             // hold a button this long for "hold" actions
  constexpr uint32_t MENU_IDLE_MS = 30000;       // leave the menu after this long untouched
  constexpr uint32_t REPEAT_DELAY_MS = 500;      // +/- auto-repeat starts after this
  constexpr uint32_t REPEAT_RATE_MS = 120;       // ...and repeats this often
}
