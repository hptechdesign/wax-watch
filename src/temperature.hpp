// DS18B20 probe, read without blocking: start a conversion, come back when
// it's done. Copes with the probe being missing or unplugged.
#pragma once

#include <cstdint>

class One_wire;

class TemperatureSensor
{
public:
  explicit TemperatureSensor(unsigned pin);
  ~TemperatureSensor();

  void begin(uint32_t now_ms);

  // Call often. Returns true when a new reading has arrived.
  bool poll(uint32_t now_ms);

  bool valid() const { return valid_; }
  float celsius() const { return celsius_; }

private:
  enum class State { Searching, Converting };

  bool find_probe();
  void start_conversion(uint32_t now_ms);

  One_wire *bus_;
  State state_ = State::Searching;
  uint32_t next_ms_ = 0;
  bool valid_ = false;
  bool first_reading_ = true;
  int errors_ = 0;
  float celsius_ = 0.0f;
};
