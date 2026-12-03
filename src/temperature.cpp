#include "temperature.hpp"
#include "config.hpp"

#include <cstdio>

#include "pico/stdlib.h"
#include "modules/pico-onewire/api/one_wire.h"

namespace
{
  constexpr int MAX_ERRORS = 3; // bad reads in a row before we say "no probe"
  constexpr float MIN_VALID = -55.0f, MAX_VALID = 125.0f; // DS18B20 range
  constexpr float POWER_ON_VALUE = 85.0f; // what the probe reports before its first conversion
}

TemperatureSensor::TemperatureSensor(unsigned pin) : bus_(new One_wire(pin)) {}

TemperatureSensor::~TemperatureSensor() { delete bus_; }

void TemperatureSensor::begin(uint32_t now_ms)
{
  bus_->init();
  state_ = State::Searching;
  next_ms_ = now_ms;
}

bool TemperatureSensor::find_probe()
{
  return bus_->find_and_count_devices_on_bus() > 0;
}

void TemperatureSensor::start_conversion(uint32_t now_ms)
{
  rom_address_t &addr = One_wire::get_address(0);
  bus_->convert_temperature(addr, false, false);
  state_ = State::Converting;
  next_ms_ = now_ms + cfg::SENSOR_CONVERSION_MS;
}

bool TemperatureSensor::poll(uint32_t now_ms)
{
  if ((int32_t)(now_ms - next_ms_) < 0)
    return false;

  if (state_ == State::Searching)
  {
    if (find_probe())
    {
      printf("\nTemperature probe found");
      first_reading_ = true;
      errors_ = 0;
      start_conversion(now_ms);
    }
    else
    {
      next_ms_ = now_ms + cfg::SENSOR_RETRY_MS;
    }
    return false;
  }

  // Converting: the result should be ready now
  rom_address_t &addr = One_wire::get_address(0);
  float t = bus_->temperature(addr);
  bool ok = t != One_wire::invalid_conversion && t >= MIN_VALID && t <= MAX_VALID;

  // The probe says exactly 85.0 until its first conversion finishes; ignore
  // that once after (re)connecting, as real wax can genuinely be 85 degrees.
  if (ok && first_reading_ && t == POWER_ON_VALUE)
  {
    first_reading_ = false;
    start_conversion(now_ms);
    return false;
  }

  if (ok)
  {
    first_reading_ = false;
    errors_ = 0;
    celsius_ = t;
    valid_ = true;
    start_conversion(now_ms);
    return true;
  }

  if (++errors_ >= MAX_ERRORS)
  {
    printf("\nTemperature probe lost");
    valid_ = false;
    state_ = State::Searching;
    next_ms_ = now_ms + cfg::SENSOR_RETRY_MS;
  }
  else
  {
    start_conversion(now_ms);
  }
  return false;
}
