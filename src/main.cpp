// Wax Watch (Wax Melt Monitor 3.0)
// A wax thermometer for handmade candles: Raspberry Pi Pico W, Pimoroni Pico
// Display 2.0 and a DS18B20 probe, with alerts and hob control through
// Home Assistant.
//
// This file only wires the hardware to the app. What it does lives in
// app.cpp; the screens are in ui.cpp and splash.cpp; Wi-Fi in link.cpp.

#include <cstdio>

#include "pico/stdlib.h"
#include "hardware/watchdog.h"

#include "drivers/st7789/st7789.hpp"
#include "libraries/pico_display_2/pico_display_2.hpp"
#include "libraries/pico_graphics/pico_graphics.hpp"
#include "drivers/rgbled/rgbled.hpp"
#include "drivers/button/button.hpp"

#include "app.hpp"
#include "buttons.hpp"
#include "config.hpp"
#include "link.hpp"
#include "settings.hpp"
#include "temperature.hpp"

using namespace pimoroni;

namespace
{
  ST7789 st7789(320, 240, ROTATE_0, false, get_spi_pins(BG_SPI_FRONT));
  PicoGraphics_PenRGB565 graphics(st7789.width, st7789.height, nullptr);
  RGBLED led(PicoDisplay2::LED_R, PicoDisplay2::LED_G, PicoDisplay2::LED_B);
  pimoroni::Button button_a(PicoDisplay2::A), button_b(PicoDisplay2::B), button_x(PicoDisplay2::X), button_y(PicoDisplay2::Y);

  uint32_t now_ms() { return to_ms_since_boot(get_absolute_time()); }

  uint8_t read_buttons()
  {
    return (button_a.raw() ? 1u << BTN_A : 0) | (button_b.raw() ? 1u << BTN_B : 0) |
           (button_x.raw() ? 1u << BTN_X : 0) | (button_y.raw() ? 1u << BTN_Y : 0);
  }
}

int main()
{
  stdio_init_all();
  if (watchdog_caused_reboot())
    printf("\nRestarted by the watchdog (the program had frozen)");
  printf("\nWax Watch (Wax Melt Monitor 2.0) starting");

  st7789.set_backlight(255);
  led.set_brightness(128);
  TemperatureSensor sensor(cfg::TEMP_SENSOR_PIN);
  ButtonGestures gestures;

  uint32_t now = now_ms();
  sensor.begin(now);
  App app(settings::load(), now);

  // Show the first frame of the start-up while the Wi-Fi chip starts
  app.draw(graphics);
  st7789.update(&graphics);
  ha::begin();

  // If the loop below stops for cfg::WATCHDOG_TIMEOUT_MS, the Pico restarts
  watchdog_enable(cfg::WATCHDOG_TIMEOUT_MS, true);

  while (true)
  {
    uint32_t frame_start = now_ms();
    watchdog_update();

    bool new_reading = sensor.poll(frame_start);
    ButtonEvents ev = gestures.update(read_buttons(), frame_start);
    ha::poll(frame_start);
    app.update(frame_start, ev, sensor.valid(), sensor.celsius(), new_reading, ha::state(frame_start));

    // Messages for Home Assistant: one at a time; thrown away if Wi-Fi isn't set up
    static char msg[400];
    if (ha::disabled())
      while (app.take_message(msg, sizeof(msg)))
        ;
    else if (ha::ready() && app.take_message(msg, sizeof(msg)))
      ha::post(msg, frame_start);

    Settings to_save;
    if (app.take_settings_to_save(to_save))
      settings::save(to_save);

    app.draw(graphics);
    st7789.update(&graphics);

    Colour c = app.led();
    led.set_rgb(c.r8(), c.g8(), c.b8());

    uint32_t spent = now_ms() - frame_start;
    if (spent < cfg::FRAME_MS)
      sleep_ms(cfg::FRAME_MS - spent);
  }
}
