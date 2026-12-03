#include "alarm.hpp"
#include "config.hpp"

#include <cmath>

void Alarm::update(bool valid, float celsius, float setpoint, uint32_t now_ms)
{
  if (!valid)
  {
    at_temp_ = false;
    alerting_ = false;
    return;
  }

  float distance = std::fabs(celsius - setpoint);
  at_temp_ = distance <= cfg::AT_TEMP_BAND;

  if (armed_ && at_temp_)
  {
    alerting_ = true;
    armed_ = false;
    started_ms_ = now_ms;
  }

  if (alerting_ && now_ms - started_ms_ > cfg::ALARM_MAX_MS)
    alerting_ = false;

  if (distance >= cfg::REARM_BAND)
  {
    armed_ = true;
    alerting_ = false;
  }
}
