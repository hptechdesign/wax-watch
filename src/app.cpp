#include "app.hpp"
#include "config.hpp"
#include "splash.hpp"
#include "ui.hpp"

#include <cmath>
#include <cstdio>

namespace
{
  constexpr float RATE_MIN = 0.3f;   // degrees/min before we estimate a time
  constexpr float EASE_TEMP = 0.15f; // how quickly the shown number catches up
  constexpr float EASE_COLOUR = 0.04f;
  const Colour SETPOINT_BG{58, 46, 70};
}

App::App(const Settings &s, uint32_t now_ms) : now_(now_ms), mode_since_(now_ms), settings_(s) {}

void App::update(uint32_t now_ms, const ButtonEvents &ev, bool probe_ok, float celsius, bool new_reading)
{
  now_ = now_ms;
  probe_ok_ = probe_ok;

  if (probe_ok && new_reading)
  {
    if (have_reading_ && now_ms > last_reading_ms_)
    {
      float per_min = (celsius - last_reading_) * 60000.0f / (float)(now_ms - last_reading_ms_);
      rate_per_min_ = rate_per_min_ * 0.85f + per_min * 0.15f;
    }
    else
    {
      shown_ = celsius; // first reading: no easing from zero
    }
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

  // Alarm and the "at temperature" timer run in every mode
  bool valid = probe_ok_ && have_reading_;
  alarm_.update(valid, celsius_, settings_.setpoint, now_ms);
  if (valid && celsius_ >= settings_.setpoint - cfg::AT_TEMP_BAND)
    hot_.start(now_ms);
  else
    hot_.stop(now_ms);

  // Background colour drifts smoothly towards the colour for the temperature
  Colour target = valid ? palette::for_temperature(shown_, settings_.setpoint) : palette::NO_PROBE;

  switch (mode_)
  {
  case Mode::Splash:
    bg_.jump(target);
    if (now_ms - mode_since_ >= cfg::SPLASH_MS || ev.any)
    {
      mode_ = Mode::Main;
      mode_since_ = now_ms;
    }
    break;
  case Mode::Main:
    bg_.step(target, EASE_COLOUR);
    update_main(ev);
    break;
  case Mode::Setpoint:
    bg_.step(target, EASE_COLOUR);
    update_setpoint(ev);
    break;
  }
}

void App::update_main(const ButtonEvents &ev)
{
  if (ev.combo_xy)
  {
    mode_ = Mode::Setpoint;
    mode_since_ = now_;
    edit_setpoint_ = settings_.setpoint;
    last_input_ = now_;
    return;
  }
  if (ev.tapped(BTN_A))
    timer_.toggle(now_);
  if (ev.held(BTN_B))
    timer_.reset();
  if (ev.held(BTN_X))
  {
    hot_.reset();
    // still at temperature? then it carries on counting from zero
    if (probe_ok_ && have_reading_ && celsius_ >= settings_.setpoint - cfg::AT_TEMP_BAND)
      hot_.start(now_);
  }
  if (ev.tapped(BTN_Y))
    alarm_.silence();
}

void App::update_setpoint(const ButtonEvents &ev)
{
  if (ev.any)
    last_input_ = now_;

  if (ev.pressed(BTN_A))
    edit_setpoint_ = std::fmin(edit_setpoint_ + 1.0f, cfg::SETPOINT_MAX);
  if (ev.pressed(BTN_B))
    edit_setpoint_ = std::fmax(edit_setpoint_ - 1.0f, cfg::SETPOINT_MIN);

  if (ev.tapped(BTN_X))
    leave_setpoint(true);
  else if (ev.tapped(BTN_Y))
    leave_setpoint(false);
  else if (now_ - last_input_ >= cfg::SETPOINT_IDLE_MS)
    leave_setpoint(true);
}

void App::leave_setpoint(bool keep)
{
  if (keep && edit_setpoint_ != settings_.setpoint)
  {
    settings_.setpoint = edit_setpoint_;
    save_pending_ = true;
  }
  mode_ = Mode::Main;
  mode_since_ = now_;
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
  return ((now_ - alarm_.alert_started_ms()) / 400) % 2 == 0;
}

const char *App::status_text()
{
  if (!probe_ok_)
    return "No probe - check plug";
  if (!have_reading_)
    return "Reading...";
  if (alarm_.at_temp())
    return "Ready to pour";

  float sp = settings_.setpoint;
  bool below = celsius_ < sp;
  float to_go = below ? (sp - cfg::AT_TEMP_BAND) - celsius_ : celsius_ - (sp + cfg::AT_TEMP_BAND);
  bool heading = below ? rate_per_min_ >= RATE_MIN : rate_per_min_ <= -RATE_MIN;

  if (heading && to_go > 0)
  {
    float mins = to_go / std::fabs(rate_per_min_);
    if (mins < 1.0f)
      snprintf(status_, sizeof(status_), below ? "Warming, nearly there" : "Cooling, nearly there");
    else if (mins < 100.0f)
      snprintf(status_, sizeof(status_), below ? "Warming, ~%.0f min" : "Cooling, ~%.0f min", mins);
    else
      snprintf(status_, sizeof(status_), below ? "Warming slowly" : "Cooling slowly");
    return status_;
  }
  return below ? "Below pour temp" : "Above pour temp";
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
    v.probe_ok = probe_ok_ && have_reading_;
    v.celsius = shown_;
    v.setpoint = settings_.setpoint;
    v.alerting = alarm_.alerting();
    v.bg = v.alerting ? (flash_on() ? palette::GOLD : palette::CREAM) : bg_.current();
    if (v.alerting)
      bg_.jump(palette::GOLD); // settle on gold afterwards, no jump in colour
    v.status = status_text();
    v.timer_ms = timer_.elapsed_ms(now_);
    v.timer_running = timer_.running();
    v.timer_started = timer_.started();
    v.hot_ms = hot_.elapsed_ms(now_);
    v.hot_running = hot_.running();
    ui::draw_main(g, v);
    break;
  }

  case Mode::Setpoint:
    ui::draw_setpoint(g, ui::SetpointView{edit_setpoint_, settings_.setpoint, SETPOINT_BG});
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
  if (alarm_.alerting())
    return flash_on() ? palette::GOLD : Colour{0, 0, 0};
  if (alarm_.at_temp())
    return Colour{palette::GOLD.r * 0.25f, palette::GOLD.g * 0.25f, palette::GOLD.b * 0.25f};
  return Colour{0, 0, 0};
}

bool App::buzzer() const
{
  if (!alarm_.alerting())
    return false;
  // two short beeps every two seconds
  uint32_t phase = (now_ - alarm_.alert_started_ms()) % 2000;
  return phase < 120 || (phase >= 240 && phase < 360);
}
