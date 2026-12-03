# Wax Watch (Wax Melt Monitor 3.0)

A wax thermometer for making candles by hand. It follows the steps of a batch (melt, add fragrance, stir, cool, pour), shows the wax temperature in large digits on a background that shifts with the temperature, and alerts on screen, and on a phone through Home Assistant, at each step. It can also switch the hob through a smart plug to heat the wax and hold it at the pour temperature.

Made for Holme Valley Hygge candles. At start-up it shows the Holme Valley Hygge badge, then an amber jar candle lighting on a table in a snowy night. Press any button to skip.

**Hardware:** Raspberry Pi Pico W · Pimoroni Pico Display 2.0 (320×240 screen, 4 buttons, RGB LED) · DS18B20 temperature probe on GP2 · 3D-printed case. Wax melted in a jug standing in a pan of water (a water bath) on a hotplate.

## The steps

Five dots at the top of the screen show the step:

1. **Heating:** to the melt temperature (default 85 °C), with an estimate of the minutes left.
2. **Add fragrance:** alert. Add the fragrance, then press **Fragrance in** (A).
3. **Stirring:** a countdown (default 2 min). Then an alert to turn the heat off.
4. **Cooling:** a "pour in" estimate, and a "get the jars ready" alert a few degrees early (default 3 °C).
5. **Pour:** alert at the pour temperature (default 62 °C). A "too cool" alert if it drops 3 °C below.

The pour alert only comes on the way down, after the melt. Turned on while the wax is already cooling, Wax Watch skips to Cooling. Once the wax drops below 40 °C it starts again at Heating, and holding **New batch** (X) does the same.

## Buttons

| Button | Main screen | Menu | Changing a value |
|---|---|---|---|
| **A** (top left) | The step's action, as labelled: Heat on/off, Fragrance in, Done (stirring), Hold off | Up | + |
| **B** (bottom left) | Start / stop the timer (hold 1 s: reset it) | Down | − |
| **X** (top right) | Hold 1 s: New batch | Change | Save |
| **Y** (bottom right) | Menu, or Quiet while an alert flashes | Back | Cancel |

## Settings menu

Each setting shows a plain-English description when selected. Settings survive unplugging.

| Setting | Default | |
|---|---|---|
| Melt temp | 85 °C | Alert to add the fragrance at this temperature |
| Pour temp | 62 °C | Alert to pour when the wax cools to this |
| Get ready | 3 ° early | Early alert before pouring (Off to turn it off) |
| Stir time | 2 min | Countdown after Fragrance in (None to skip it) |
| Phone alerts | On | Alerts also go to the phone through Home Assistant |
| Hob control | Off | Off, Heat (heat to the melt temperature after Heat on, then off to cool), or Heat+hold (also keep the wax at the pour temperature) |
| Hold for | 30 min | Stop holding the pour temperature after this long |
| Wi-Fi | | Status: OK, No HA, Joining, Not set up |

## Home Assistant and hob control

Wax Watch POSTs a small JSON message to a Home Assistant webhook every 10–15 s, and at once for alerts and hob changes, e.g.:

```json
{"type":"event","event":"pour_now","message":"Wax is down to 62°C - pour now!","notify":true,
 "temp":62.8,"stage":"pour","melt":85,"pour":62,"eta_min":null,
 "hob_mode":"off","heat":false,"hob":false,"version":"3.0"}
```

The Home Assistant automation sends `message` to the phone when `notify` is true, and switches the hob's smart plug to match `hob`. It should also turn the plug off if no message arrives for a minute, in case Wax Watch stops.

**Hob control** works only when the setting is on *and* Heat on was pressed for this batch. It uses time-proportioning over 60 s windows (the relay never switches more often than every 10 s), aiming for the melt temperature through steps 1–3, off while cooling, and the pour temperature in step 5 with Heat+hold. Safety: off if the probe is lost, at 95 °C, if full heat raises the temperature less than 1 °C in 15 min (probe out of the wax?), and after 3 hours. The control gains in `config.hpp` are a starting point and need tuning on the real setup.

**Wi-Fi details:** copy `src/secrets.example.hpp` to `src/secrets.hpp` and fill it in. Git ignores `secrets.hpp`; never commit it.

## Code layout (`src/`)

| File | What it does |
|---|---|
| `main.cpp` | Hardware set-up and the main loop |
| `app.cpp` | The device's behaviour: screens, alerts, messages for Home Assistant |
| `batch.cpp` | The five steps, worked out from the temperature |
| `heater.cpp` | Hob control and its safety checks |
| `menu.cpp` | The settings menu and its descriptions |
| `link.cpp`, `lwipopts.h` | Wi-Fi and the HTTP POST to Home Assistant (Pico W only) |
| `ui.cpp`, `splash.cpp`, `logo.cpp`, `draw.hpp` | Drawing: main screen, menu, start-up animation, logo |
| `palette.cpp` | The colour scale and smooth colour fading |
| `buttons.cpp`, `stopwatch.hpp` | Button gestures (tap, hold, repeat) and the timer |
| `temperature.cpp` | Non-blocking DS18B20 reads, coping with an unplugged probe |
| `settings.cpp`, `settings_values.cpp` | Settings in the last 4 KB of flash (magic, version, CRC; keeps 2.x's pour temperature), defaults and limits |
| `config.hpp` | Every pin, temperature and timing value in one place |

Everything apart from `main.cpp`, `link.cpp`, `settings.cpp` and `temperature.cpp` is free of hardware, so it also compiles on a PC.

## Building

Needs the Pico SDK (developed with 1.5.1), [pimoroni-pico](https://github.com/pimoroni/pimoroni-pico), the Arm GNU toolchain, CMake and Ninja. The SDK paths default to `C:/VSARM/...`; override them with `-DPICO_SDK_PATH=` and `-DPIMORONI_PICO_PATH=` or environment variables.

```sh
git submodule update --init
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

**To install:** hold BOOTSEL while plugging the Pico in, or open its USB serial port at 1200 baud. Then copy `build/wax-watch.uf2` to the `RPI-RP2` drive.

## PC preview

`tools/preview/build.sh [output folder]` compiles the app and screens with a PC compiler (e.g. MSYS2 mingw64 g++) and writes PNG screenshots of simulated scenarios: start-up, a whole batch with its alerts, hob control, no probe and the menu. It also prints the alert messages Home Assistant would receive. Use it to check UI changes before installing.
