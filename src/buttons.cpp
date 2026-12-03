#include "buttons.hpp"
#include "config.hpp"

ButtonEvents ButtonGestures::update(uint8_t down, uint32_t now_ms)
{
  ButtonEvents ev;
  int count_down = 0;
  for (int b = 0; b < BTN_COUNT; ++b)
    if (down & (1u << b))
      ++count_down;

  for (int b = 0; b < BTN_COUNT; ++b)
  {
    State &s = s_[b];
    bool is_down = down & (1u << b);
    uint8_t bit = 1u << b;

    if (is_down && !s.down)
    {
      // just pressed
      s.down = true;
      s.used = false;
      s.since_ms = now_ms;
      s.next_repeat_ms = now_ms + cfg::REPEAT_DELAY_MS;
      ev.press |= bit;
      ev.any = true;
    }
    else if (is_down)
    {
      // still held
      if ((int32_t)(now_ms - s.next_repeat_ms) >= 0)
      {
        ev.press |= bit;
        s.next_repeat_ms = now_ms + cfg::REPEAT_RATE_MS;
      }
      if (!s.used && count_down == 1 && now_ms - s.since_ms >= cfg::HOLD_MS)
      {
        ev.hold |= bit;
        s.used = true;
      }
    }
    else if (s.down)
    {
      // just released
      s.down = false;
      if (!s.used && now_ms - s.since_ms < cfg::HOLD_MS)
        ev.tap |= bit;
    }

    // Two or more buttons together never count as taps or holds
    if (is_down && count_down > 1)
      s.used = true;
  }

  // Hidden combo: X and Y held together
  const State &x = s_[BTN_X], &y = s_[BTN_Y];
  if (x.down && y.down)
  {
    uint32_t since = (x.since_ms > y.since_ms) ? x.since_ms : y.since_ms;
    if (!combo_fired_ && now_ms - since >= cfg::SETPOINT_COMBO_MS)
    {
      ev.combo_xy = true;
      combo_fired_ = true;
    }
  }
  else
  {
    combo_fired_ = false;
  }

  return ev;
}
