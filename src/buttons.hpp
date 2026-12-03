// Turns raw button states into gestures: tap, hold, press + auto-repeat, and
// the hidden X+Y "change setpoint" combo. No hardware here: main.cpp reads
// the pins and passes them in, so this can also run in the PC preview.
#pragma once

#include <cstdint>

enum Button : uint8_t
{
  BTN_A = 0, // top left
  BTN_B = 1, // bottom left
  BTN_X = 2, // top right
  BTN_Y = 3, // bottom right
  BTN_COUNT
};

struct ButtonEvents
{
  uint8_t tap = 0;    // bit per button: released quickly, on its own
  uint8_t hold = 0;   // held for cfg::HOLD_MS on its own (fires once)
  uint8_t press = 0;  // went down, or auto-repeat while held (for +/-)
  bool combo_xy = false; // X and Y held together for cfg::SETPOINT_COMBO_MS
  bool any = false;      // anything went down this frame

  bool tapped(Button b) const { return tap & (1u << b); }
  bool held(Button b) const { return hold & (1u << b); }
  bool pressed(Button b) const { return press & (1u << b); }
};

class ButtonGestures
{
public:
  // down: bit per button, 1 = pressed
  ButtonEvents update(uint8_t down, uint32_t now_ms);

private:
  struct State
  {
    bool down = false;
    bool used = false; // a hold/combo already fired, or another button joined in
    uint32_t since_ms = 0;
    uint32_t next_repeat_ms = 0;
  };
  State s_[BTN_COUNT];
  bool combo_fired_ = false;
};
