#include "buzzer.hpp"
#include "config.hpp"

#include "pico/stdlib.h"
#include "hardware/clocks.h"
#include "hardware/pwm.h"

Buzzer::Buzzer(int pin) : pin_(pin)
{
  if (pin_ < 0)
    return;
  gpio_set_function(pin_, GPIO_FUNC_PWM);
  slice_ = pwm_gpio_to_slice_num(pin_);
  // Square wave at cfg::BUZZER_FREQ_HZ: clock / divider / (top + 1)
  const float divider = 4.0f;
  top_ = (unsigned)(clock_get_hz(clk_sys) / divider / cfg::BUZZER_FREQ_HZ) - 1;
  pwm_set_clkdiv(slice_, divider);
  pwm_set_wrap(slice_, top_);
  pwm_set_gpio_level(pin_, 0);
  pwm_set_enabled(slice_, true);
}

void Buzzer::set(bool on)
{
  if (pin_ < 0 || on == on_)
    return;
  on_ = on;
  pwm_set_gpio_level(pin_, on ? (top_ + 1) / 2 : 0);
}
