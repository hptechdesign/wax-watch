// The settings menu: a list of settings in plain English. Each has a short
// description, shown at the bottom of the screen when it's selected.
//
// Buttons: A up, B down, X change, Y back. While changing a value: A and B
// change it, X saves, Y cancels.
//
// No hardware or drawing here (ui.cpp draws it).
#pragma once

#include <cstdint>

#include "buttons.hpp"
#include "linkstate.hpp"
#include "settings.hpp"

class Menu
{
public:
  enum Item : uint8_t
  {
    MeltTemp,
    PourTemp,
    GetReady,
    StirTime,
    PhoneAlerts,
    HobControl,
    HoldFor,
    WiFi,
    About,
    COUNT
  };

  void open(const Settings &s, uint32_t now_ms);

  // Returns false when the menu has closed. Sets changed when a value was
  // saved (then settings() holds the new values).
  bool update(const ButtonEvents &ev, uint32_t now_ms, bool &changed);

  const Settings &settings() const { return s_; }
  int selected() const { return sel_; }
  bool editing() const { return editing_; }

  // Text for drawing ('^' marks a degree sign)
  static const char *name(Item i);
  void value(Item i, char *buf, int len, LinkState link) const; // shows the edit value while editing
  const char *description(Item i, LinkState link) const;
  static bool changeable(Item i) { return i != WiFi && i != About; }

private:
  void step(int dir);

  Settings s_{};    // saved values
  Settings edit_{}; // the value being changed
  int sel_ = 0;
  bool editing_ = false;
  uint32_t last_input_ = 0;
};
