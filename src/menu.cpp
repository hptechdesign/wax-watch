#include "menu.hpp"
#include "config.hpp"

#include <cstdio>

void Menu::open(const Settings &s, uint32_t now_ms)
{
  s_ = s;
  edit_ = s;
  sel_ = 0;
  editing_ = false;
  last_input_ = now_ms;
}

const char *Menu::name(Item i)
{
  switch (i)
  {
  case MeltTemp: return "Melt temp";
  case PourTemp: return "Pour temp";
  case GetReady: return "Get ready";
  case StirTime: return "Stir time";
  case PhoneAlerts: return "Phone alerts";
  case HobControl: return "Hob control";
  case HoldFor: return "Hold for";
  case WiFi: return "Wi-Fi";
  case About: return "About";
  default: return "";
  }
}

static const char *hob_text(HobMode m)
{
  switch (m)
  {
  case HobMode::Off: return "Off";
  case HobMode::Heat: return "Heat";
  case HobMode::HeatHold: return "Heat+hold";
  }
  return "?";
}

void Menu::value(Item i, char *buf, int len, LinkState link) const
{
  const Settings &v = (editing_ && i == sel_) ? edit_ : s_;
  switch (i)
  {
  case MeltTemp: snprintf(buf, len, "%.0f^", v.melt_temp); break;
  case PourTemp: snprintf(buf, len, "%.0f^", v.pour_temp); break;
  case GetReady:
    if (v.ready_offset == 0)
      snprintf(buf, len, "Off");
    else
      snprintf(buf, len, "%d^ early", v.ready_offset);
    break;
  case StirTime:
    if (v.stir_min == 0)
      snprintf(buf, len, "None");
    else
      snprintf(buf, len, "%d min", v.stir_min);
    break;
  case PhoneAlerts: snprintf(buf, len, v.phone_alerts ? "On" : "Off"); break;
  case HobControl: snprintf(buf, len, "%s", hob_text(v.hob_mode)); break;
  case HoldFor: snprintf(buf, len, "%d min", v.hold_max_min); break;
  case WiFi:
    switch (link)
    {
    case LinkState::NoChip: snprintf(buf, len, "No chip"); break;
    case LinkState::NotSetUp: snprintf(buf, len, "Not set up"); break;
    case LinkState::Joining: snprintf(buf, len, "Joining"); break;
    case LinkState::NoHA: snprintf(buf, len, "No HA"); break;
    case LinkState::OK: snprintf(buf, len, "OK"); break;
    }
    break;
  case About: snprintf(buf, len, "v%s", cfg::VERSION); break;
  default: buf[0] = 0;
  }
}

const char *Menu::description(Item i, LinkState link) const
{
  const Settings &v = (editing_ && i == sel_) ? edit_ : s_;
  switch (i)
  {
  case MeltTemp: return "Alert to add the fragrance when the wax reaches this.";
  case PourTemp: return "Alert to pour when the wax cools to this.";
  case GetReady: return "An early alert, this many degrees before pouring.";
  case StirTime: return "Stir countdown, started by pressing Fragrance in.";
  case PhoneAlerts: return v.phone_alerts ? "Alerts also go to the phone via Home Assistant."
                                          : "Alerts show on this screen only.";
  case HobControl:
    switch (v.hob_mode)
    {
    case HobMode::Off: return "Wax Watch never switches the hob.";
    case HobMode::Heat: return "Press Heat on: heats to the melt temp, then off to cool.";
    case HobMode::HeatHold: return "As Heat, then keeps the wax at the pour temp.";
    }
    return "";
  case HoldFor: return "Stop keeping the wax at the pour temp after this long.";
  case WiFi:
    switch (link)
    {
    case LinkState::NoChip: return "This board has no Wi-Fi chip.";
    case LinkState::NotSetUp: return "Wi-Fi details aren't set up yet.";
    case LinkState::Joining: return "Connecting to the Wi-Fi...";
    case LinkState::NoHA: return "On Wi-Fi, but Home Assistant isn't answering.";
    case LinkState::OK: return "Connected to Home Assistant.";
    }
    return "";
  case About: return "Wax Watch, made for Holme Valley Hygge.";
  default: return "";
  }
}

void Menu::step(int dir)
{
  switch ((Item)sel_)
  {
  case MeltTemp: edit_.melt_temp += dir; break;
  case PourTemp: edit_.pour_temp += dir; break;
  case GetReady: edit_.ready_offset += dir; break;
  case StirTime: edit_.stir_min += dir; break;
  case PhoneAlerts: edit_.phone_alerts = !edit_.phone_alerts; break;
  case HobControl: edit_.hob_mode = (HobMode)(((int)edit_.hob_mode + (dir > 0 ? 1 : 2)) % 3); break;
  case HoldFor: edit_.hold_max_min += dir * cfg::HOLD_STEP; break;
  default: break;
  }
  edit_.clamp(); // stops at the limits (and keeps pour below melt)
}

bool Menu::update(const ButtonEvents &ev, uint32_t now_ms, bool &changed)
{
  changed = false;
  if (ev.any)
    last_input_ = now_ms;
  if (now_ms - last_input_ >= cfg::MENU_IDLE_MS)
    return false; // left alone: close, dropping any unsaved change

  if (!editing_)
  {
    if (ev.pressed(BTN_A))
      sel_ = (sel_ + COUNT - 1) % COUNT;
    if (ev.pressed(BTN_B))
      sel_ = (sel_ + 1) % COUNT;
    if (ev.tapped(BTN_X) && changeable((Item)sel_))
    {
      editing_ = true;
      edit_ = s_;
    }
    if (ev.tapped(BTN_Y))
      return false;
    return true;
  }

  if (ev.pressed(BTN_A))
    step(+1);
  if (ev.pressed(BTN_B))
    step(-1);
  if (ev.tapped(BTN_X))
  {
    editing_ = false;
    if (edit_.melt_temp != s_.melt_temp || edit_.pour_temp != s_.pour_temp ||
        edit_.ready_offset != s_.ready_offset || edit_.stir_min != s_.stir_min ||
        edit_.phone_alerts != s_.phone_alerts || edit_.hob_mode != s_.hob_mode ||
        edit_.hold_max_min != s_.hold_max_min)
    {
      s_ = edit_;
      changed = true;
    }
  }
  if (ev.tapped(BTN_Y))
  {
    editing_ = false;
    edit_ = s_;
  }
  return true;
}
