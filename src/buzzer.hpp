// Piezo buzzer on a PWM pin. Does nothing if cfg::BUZZER_PIN is -1.
#pragma once

class Buzzer
{
public:
  explicit Buzzer(int pin);
  void set(bool on);

private:
  int pin_;
  unsigned slice_ = 0;
  unsigned top_ = 0;
  bool on_ = false;
};
