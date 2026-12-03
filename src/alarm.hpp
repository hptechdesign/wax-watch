// Decides when the wax is "at temperature" and when to raise the alarm.
//
// The alarm goes off once each time the temperature arrives within
// cfg::AT_TEMP_BAND of the setpoint (from above or below). It stops when
// silenced or after cfg::ALARM_MAX_MS, and re-arms once the temperature has
// moved cfg::REARM_BAND away again.
#pragma once

#include <cstdint>

class Alarm
{
public:
  void update(bool valid, float celsius, float setpoint, uint32_t now_ms);
  void silence() { alerting_ = false; }

  bool at_temp() const { return at_temp_; }
  bool alerting() const { return alerting_; }
  uint32_t alert_started_ms() const { return started_ms_; }

private:
  bool armed_ = true;
  bool at_temp_ = false;
  bool alerting_ = false;
  uint32_t started_ms_ = 0;
};
