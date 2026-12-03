// Wax Watch: all the numbers you might want to tweak, in one place.
#pragma once

#include <cstdint>

namespace cfg
{
  // ---- Hardware pins -------------------------------------------------------
  // Pico Display 2.0 uses GP6-8 (RGB LED), GP12-15 (buttons A, B, X, Y) and
  // GP16-20 (screen). The DS18B20 probe is on GP2.
  constexpr unsigned TEMP_SENSOR_PIN = 2;

  // Piezo buzzer. None fitted yet: -1 disables it. To add one, wire a piezo
  // between GP22 (physical pin 29) and GND (pin 28) and set this to 22.
  constexpr int BUZZER_PIN = -1;
  constexpr unsigned BUZZER_FREQ_HZ = 2700; // typical piezo resonance

  // Reserved for later: relay output for hotplate control (not used yet).
  // constexpr int HEATER_RELAY_PIN = 26;

  // ---- Setpoint ------------------------------------------------------------
  constexpr float SETPOINT_DEFAULT = 62.0f; // pour temperature, degrees C
  constexpr float SETPOINT_MIN = 30.0f;
  constexpr float SETPOINT_MAX = 100.0f;

  // "At temperature" means within this many degrees of the setpoint...
  constexpr float AT_TEMP_BAND = 1.0f;
  // ...and the alarm re-arms once the temperature is this far away again.
  constexpr float REARM_BAND = 3.0f;

  // ---- Colours -------------------------------------------------------------
  // Bottom of the colour scale (room temperature) and how far above the
  // setpoint the "too hot" colours reach their deepest shade.
  constexpr float COLD_TEMP = 20.0f;
  constexpr float HOT_SPAN = 20.0f;

  // ---- Timing --------------------------------------------------------------
  constexpr uint32_t FRAME_MS = 33;             // ~30 frames per second
  constexpr uint32_t WATCHDOG_TIMEOUT_MS = 3000; // restart if frozen this long
  constexpr uint32_t SPLASH_MS = 7400;           // start-up animation length (logo, then candle)
  constexpr uint32_t SENSOR_CONVERSION_MS = 800; // DS18B20 12-bit takes 750 ms
  constexpr uint32_t SENSOR_RETRY_MS = 2000;     // look for a missing probe this often
  constexpr uint32_t ALARM_MAX_MS = 60000;       // stop flashing after a minute anyway
  constexpr uint32_t HOLD_MS = 1000;             // hold this long to reset a timer
  constexpr uint32_t SETPOINT_COMBO_MS = 3000;   // hold X+Y this long to change the setpoint
  constexpr uint32_t SETPOINT_IDLE_MS = 10000;   // leave setpoint mode (saving) after this
  constexpr uint32_t REPEAT_DELAY_MS = 500;      // +/- auto-repeat starts after this
  constexpr uint32_t REPEAT_RATE_MS = 120;       // ...and repeats this often
}
