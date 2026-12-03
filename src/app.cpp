#include "app.hpp"
#include "config.hpp"
#include "splash.hpp"
#include "ui.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>

namespace
{
  constexpr float EASE_TEMP = 0.15f; // how quickly the shown number catches up
  constexpr float EASE_COLOUR = 0.04f;
  const Colour MENU_BG{44, 36, 58};
  const char *DEG = "\xc2\xb0"; // degree sign (UTF-8) for phone messages

  const char *hob_mode_name(HobMode m)
  {
    switch (m)
    {
    case HobMode::Off: return "off";
    case HobMode::Heat: return "heat";
    case HobMode::HeatHold: return "heat_hold";
    }
    return "off";
  }
}

App::App(const Settings &s, uint32_t now_ms) : now_(now_ms), mode_since_(now_ms), settings_(s) {}

void App::update(uint32_t now_ms, const ButtonEvents &ev, bool probe_ok, float celsius,
                 bool new_reading, LinkState link)
{
  now_ = now_ms;
  probe_ok_ = probe_ok;
  link_ = link;

  if (probe_ok && new_reading)
  {
    if (have_reading_ && now_ms > last_reading_ms_)
    {
      float per_min = (celsius - last_reading_) * 60000.0f / (float)(now_ms - last_reading_ms_);
      rate_per_min_ = rate_per_min_ * 0.85f + per_min * 0.15f;
    }
    else
      shown_ = celsius; // first reading: no easing from zero
    last_reading_ = celsius;
    last_reading_ms_ = now_ms;
    have_reading_ = true;
    celsius_ = celsius;
  }
  if (!probe_ok)
  {
    have_reading_ = false;
    rate_per_min_ = 0;
  }
  shown_ += (celsius_ - shown_) * EASE_TEMP;

  // The steps, alerts and hob run in every mode, even in the menu
  Event e = batch_.update(valid(), celsius_, rate_per_min_, settings_, heater_.on(), now_ms);
  if (e != Event::None)
    raise(e);
  e = heater_.update(valid(), celsius_, rate_per_min_, batch_.stage(), batch_.stage_since_ms(), settings_, now_ms);
  if (e != Event::None)
    raise(e);
  if (alerting_ && now_ms - alert_started_ >= cfg::ALARM_MAX_MS)
    alerting_ = false;

  // Keep Home Assistant up to date (and at once when the hob should switch)
  uint32_t every = settings_.hob_mode != HobMode::Off ? cfg::STATUS_EVERY_HOB_MS : cfg::STATUS_EVERY_MS;
  if (heater_.on() != last_hob_on_ || last_status_ == 0 || now_ms - last_status_ >= every)
    queue("status", Event::None);

  // Background colour drifts smoothly towards the colour for the temperature
  Colour target = valid() ? palette::for_temperature(shown_, settings_.pour_temp, settings_.melt_temp - settings_.pour_temp)
                          : palette::NO_PROBE;

  switch (mode_)
  {
  case Mode::Splash:
    bg_.jump(target);
    if (now_ms - mode_since_ >= cfg::SPLASH_MS || ev.any)
    {
      if (ev.any)
        ignore_taps_until_ = now_ms + 1500; // the skipping press isn't a tap on the main screen
      mode_ = Mode::Main;
      mode_since_ = now_ms;
    }
    break;
  case Mode::Main:
    bg_.step(target, EASE_COLOUR);
    update_main(ev);
    break;
  case Mode::Menu:
  {
    bg_.step(target, EASE_COLOUR);
    bool changed = false;
    bool open = menu_.update(ev, now_ms, changed);
    if (changed)
    {
      settings_ = menu_.settings();
      save_pending_ = true;
      queue("status", Event::None);
    }
    if (!open)
    {
      mode_ = Mode::Main;
      mode_since_ = now_ms;
    }
    break;
  }
  }
}

void App::raise(Event e)
{
  alert_ = e;
  alerting_ = true;
  alert_started_ = now_;
  queue("event", e);
}

const char *App::a_label() const
{
  switch (batch_.stage())
  {
  case Stage::Heating:
    if (settings_.hob_mode != HobMode::Off)
      return heater_.enabled() ? "Heat off" : "Heat on";
    return nullptr;
  case Stage::AddFragrance:
    return "Fragrance in";
  case Stage::Stirring:
    return "Done";
  case Stage::Cooling:
  case Stage::Pour:
    if (heater_.enabled() && settings_.hob_mode == HobMode::HeatHold)
      return "Hold off";
    return nullptr;
  }
  return nullptr;
}

void App::update_main(const ButtonEvents &ev)
{
  if ((ev.tap || ev.hold) && (int32_t)(now_ - ignore_taps_until_) < 0)
  {
    ignore_taps_until_ = 0;
    return;
  }
  if (ev.tapped(BTN_Y))
  {
    if (alerting_)
      alerting_ = false;
    else
    {
      menu_.open(settings_, now_);
      mode_ = Mode::Menu;
      mode_since_ = now_;
      return;
    }
  }

  if (ev.tapped(BTN_A) && a_label())
  {
    alerting_ = false;
    switch (batch_.stage())
    {
    case Stage::Heating:
      if (heater_.enabled())
        heater_.disable();
      else
        heater_.enable(now_);
      queue("status", Event::None);
      break;
    case Stage::AddFragrance:
      batch_.fragrance_in(now_);
      break;
    case Stage::Stirring:
      batch_.stir_done(now_);
      break;
    case Stage::Cooling:
    case Stage::Pour:
      heater_.disable();
      queue("status", Event::None);
      break;
    }
  }

  if (ev.tapped(BTN_B))
    timer_.toggle(now_);
  if (ev.held(BTN_B))
    timer_.reset();

  if (ev.held(BTN_X)) // New batch
  {
    batch_.restart();
    heater_.disable();
    alerting_ = false;
    queue("status", Event::None);
  }
}

// The two lines under the temperature ('^' = degree sign)
void App::status_lines(char *l1, int n1, char *l2, int n2) const
{
  l2[0] = 0;
  if (!probe_ok_)
  {
    snprintf(l1, n1, "No probe - check plug");
    return;
  }
  if (!have_reading_)
  {
    snprintf(l1, n1, "Reading...");
    return;
  }
  const float melt = settings_.melt_temp, pour = settings_.pour_temp;
  float mins = batch_.minutes_to_target(celsius_, rate_per_min_, settings_);
  bool hob = settings_.hob_mode != HobMode::Off;

  switch (batch_.stage())
  {
  case Stage::Heating:
    // With hob control the panel shows the hob, so the estimate goes here
    if (hob && mins >= 1 && mins < 100)
      snprintf(l1, n1, "Heating to %.0f^, ~%.0f min", melt, mins);
    else
      snprintf(l1, n1, "Heating to %.0f^", melt);
    if (hob && !heater_.enabled())
      snprintf(l2, n2, "Press Heat on to start the hob");
    else if (hob)
      snprintf(l2, n2, heater_.on() ? "Hob on" : "Hob off for now");
    else
      snprintf(l2, n2, "Then add the fragrance");
    break;
  case Stage::AddFragrance:
    snprintf(l1, n1, "Add the fragrance");
    snprintf(l2, n2, "then press Fragrance in");
    break;
  case Stage::Stirring:
    snprintf(l1, n1, "Stir it in");
    snprintf(l2, n2, hob ? "Hob off when stirring ends" : "Then turn the heat off");
    break;
  case Stage::Cooling:
    if (alert_ == Event::StirDone && alerting_ && !hob)
      snprintf(l1, n1, "Turn the heat off");
    else
      snprintf(l1, n1, "Cooling to %.0f^", pour);
    if (settings_.ready_offset > 0 && celsius_ <= pour + settings_.ready_offset)
      snprintf(l2, n2, "Get the jars ready");
    else
      snprintf(l2, n2, "Leave it to cool");
    break;
  case Stage::Pour:
    if (batch_.too_cool())
    {
      snprintf(l1, n1, "Too cool to pour");
      snprintf(l2, n2, heater_.holding() ? "Warming back to %.0f^" : "Warm it back to %.0f^", pour);
    }
    else
    {
      snprintf(l1, n1, "Pour now");
      if (heater_.holding())
        snprintf(l2, n2, "Hob holding %.0f^", pour);
      else
        snprintf(l2, n2, "Pour at %.0f^", pour);
    }
    break;
  }
}

void App::message_text(Event e, char *b, int n) const
{
  const float t = celsius_, pour = settings_.pour_temp;
  bool hob = settings_.hob_mode != HobMode::Off && heater_.enabled();
  switch (e)
  {
  case Event::Melted: snprintf(b, n, "Wax is at %.0f%sC - time to add the fragrance.", settings_.melt_temp, DEG); break;
  case Event::StirDone:
    if (hob)
      snprintf(b, n, "Stirring done. Hob off - cooling to %.0f%sC.", pour, DEG);
    else
      snprintf(b, n, "Stirring done - turn the heat off. Pour at %.0f%sC.", pour, DEG);
    break;
  case Event::GetReady: snprintf(b, n, "Wax is at %.0f%sC - get the jars ready.", t, DEG); break;
  case Event::PourNow: snprintf(b, n, "Wax is down to %.0f%sC - pour now!", pour, DEG); break;
  case Event::TooCool: snprintf(b, n, "Wax has cooled to %.0f%sC, below the pour temperature.", t, DEG); break;
  case Event::HoldEnded: snprintf(b, n, "Stopped keeping the wax at %.0f%sC after %d min.", pour, DEG, settings_.hold_max_min); break;
  case Event::Overheat: snprintf(b, n, "Wax is very hot (%.0f%sC) - hob switched off.", t, DEG); break;
  case Event::CheckProbe: snprintf(b, n, "Hob switched off - check the probe is in the wax."); break;
  case Event::HeatTimeout: snprintf(b, n, "Heating was on too long - hob switched off."); break;
  case Event::None: b[0] = 0; break;
  }
}

void App::queue(const char *type, Event e)
{
  if (std::strcmp(type, "status") == 0)
  {
    last_status_ = now_ ? now_ : 1;
    last_hob_on_ = heater_.on();
  }
  if (out_count_ == OUTBOX)
  {
    // full: drop the oldest
    out_head_ = (out_head_ + 1) % OUTBOX;
    --out_count_;
  }
  char *buf = outbox_[(out_head_ + out_count_) % OUTBOX];
  const int len = sizeof(outbox_[0]);

  char temp[16], eta[16], msg[160];
  if (valid())
    snprintf(temp, sizeof(temp), "%.1f", celsius_);
  else
    snprintf(temp, sizeof(temp), "null");
  float mins = valid() ? batch_.minutes_to_target(celsius_, rate_per_min_, settings_) : -1;
  if (mins >= 0)
    snprintf(eta, sizeof(eta), "%.1f", mins);
  else
    snprintf(eta, sizeof(eta), "null");
  message_text(e, msg, sizeof(msg));

  snprintf(buf, len,
           "{\"type\":\"%s\",\"event\":\"%s\",\"message\":\"%s\",\"notify\":%s,"
           "\"temp\":%s,\"stage\":\"%s\",\"melt\":%.0f,\"pour\":%.0f,\"eta_min\":%s,"
           "\"hob_mode\":\"%s\",\"heat\":%s,\"hob\":%s,\"version\":\"%s\"}",
           type, event_name(e), msg, (e != Event::None && settings_.phone_alerts) ? "true" : "false",
           temp, stage_name(batch_.stage()), settings_.melt_temp, settings_.pour_temp, eta,
           hob_mode_name(settings_.hob_mode), heater_.enabled() ? "true" : "false",
           heater_.on() ? "true" : "false", cfg::VERSION);
  ++out_count_;
}

bool App::take_message(char *buf, int len)
{
  if (out_count_ == 0)
    return false;
  snprintf(buf, len, "%s", outbox_[out_head_]);
  out_head_ = (out_head_ + 1) % OUTBOX;
  --out_count_;
  return true;
}

bool App::take_settings_to_save(Settings &out)
{
  if (!save_pending_)
    return false;
  save_pending_ = false;
  out = settings_;
  return true;
}

bool App::flash_on() const
{
  return ((now_ - alert_started_) / 400) % 2 == 0;
}

void App::draw(pimoroni::PicoGraphics &g)
{
  switch (mode_)
  {
  case Mode::Splash:
    splash::draw(g, now_ - mode_since_, bg_.current());
    break;

  case Mode::Main:
  {
    ui::MainView v;
    v.probe_ok = valid();
    v.celsius = shown_;
    v.alerting = alerting_;
    v.bg = alerting_ ? (flash_on() ? palette::GOLD : palette::CREAM) : bg_.current();
    v.step = (int)batch_.stage();
    status_lines(v.line1, sizeof(v.line1), v.line2, sizeof(v.line2));
    v.a_label = a_label();
    v.timer_ms = timer_.elapsed_ms(now_);
    v.timer_running = timer_.running();
    v.timer_started = timer_.started();

    // Right-hand panel: whatever matters in this step
    v.panel_caption[0] = v.panel_value[0] = 0;
    v.panel_active = true;
    float mins = batch_.minutes_to_target(celsius_, rate_per_min_, settings_);
    switch (batch_.stage())
    {
    case Stage::Heating:
    case Stage::AddFragrance:
      if (settings_.hob_mode != HobMode::Off)
      {
        snprintf(v.panel_caption, sizeof(v.panel_caption), "Hob");
        snprintf(v.panel_value, sizeof(v.panel_value), heater_.on() ? "On" : "Off");
        v.panel_active = heater_.on();
      }
      else if (batch_.stage() == Stage::Heating)
      {
        snprintf(v.panel_caption, sizeof(v.panel_caption), "Melt in");
        if (valid() && mins >= 0 && mins < 100)
          ui::format_time(v.panel_value, sizeof(v.panel_value), (uint32_t)(mins * 60000.0f));
        else
        {
          snprintf(v.panel_value, sizeof(v.panel_value), "--:--");
          v.panel_active = false;
        }
      }
      else
      {
        snprintf(v.panel_caption, sizeof(v.panel_caption), "Melt at");
        snprintf(v.panel_value, sizeof(v.panel_value), "%.0f^", settings_.melt_temp);
      }
      break;
    case Stage::Stirring:
      snprintf(v.panel_caption, sizeof(v.panel_caption), "Stir");
      ui::format_time(v.panel_value, sizeof(v.panel_value), batch_.stir_left_ms(settings_, now_) + 999);
      break;
    case Stage::Cooling:
      snprintf(v.panel_caption, sizeof(v.panel_caption), "Pour in");
      if (valid() && mins >= 0 && mins < 100)
        ui::format_time(v.panel_value, sizeof(v.panel_value), (uint32_t)(mins * 60000.0f));
      else
      {
        snprintf(v.panel_value, sizeof(v.panel_value), "--:--");
        v.panel_active = false;
      }
      break;
    case Stage::Pour:
      snprintf(v.panel_caption, sizeof(v.panel_caption), "Pouring");
      ui::format_time(v.panel_value, sizeof(v.panel_value), now_ - batch_.stage_since_ms());
      break;
    }
    if (alerting_)
      bg_.jump(palette::GOLD); // settle on gold afterwards, no jump in colour
    ui::draw_main(g, v);
    break;
  }

  case Mode::Menu:
    ui::draw_menu(g, menu_, link_, MENU_BG);
    break;
  }
}

Colour App::led() const
{
  if (mode_ == Mode::Splash)
  {
    // a soft candle-flame glow during the animation
    float k = 0.25f + 0.05f * std::sin(now_ * 0.02f);
    return Colour{255 * k, 110 * k, 20 * k};
  }
  if (alerting_)
    return flash_on() ? palette::GOLD : Colour{0, 0, 0};
  if (heater_.on())
    return Colour{60, 12, 0}; // dim red: the hob is on
  if (batch_.stage() == Stage::Pour)
    return Colour{palette::GOLD.r * 0.25f, palette::GOLD.g * 0.25f, palette::GOLD.b * 0.25f};
  return Colour{0, 0, 0};
}
