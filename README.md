# Wax Watch (Wax Melt Monitor 2.0)

A wax thermometer for making candles by hand. It shows the wax temperature in large digits on a background that shifts smoothly from cool indigo to candle gold as the wax nears the pour temperature. When the wax reaches the pour temperature, the screen and the LED flash (and a buzzer beeps, if one is fitted).

Made for Holme Valley Hygge candles. At start-up it shows the Holme Valley Hygge badge, then an amber jar candle lighting on a table in a snowy night. Press any button to skip.

**Hardware:** Raspberry Pi Pico (W) · Pimoroni Pico Display 2.0 (320×240 screen, 4 buttons, RGB LED) · DS18B20 temperature probe on GP2 · 3D-printed case.

## Using it

| Button | Main screen |
|---|---|
| **A** (top left) | Start / stop the manual timer |
| **B** (bottom left) | Hold 1 s: reset the manual timer |
| **X** (top right) | Hold 1 s: reset the "at temperature" timer |
| **Y** (bottom right) | Silence the alarm |

- **Pour temperature** is 62 °C by default. To change it, hold **X + Y** together for 3 s. Then A is +1, B is −1, X saves and Y cancels. If no button is pressed for 10 s, it saves and leaves. The setting survives unplugging.
- **"At temperature"** means within ±1 °C of the pour temperature. The alarm goes off once each time the wax arrives there, from above or below. It stops when silenced, or after a minute, and re-arms once the wax is 3 °C away again.
- **The "Time at 62°" timer** counts the time the wax has been at or above the pour temperature. It pauses below it and resumes above it.
- **The status line** shows "Warming" or "Cooling", with an estimate of the minutes left based on the current rate.
- **Watchdog:** if the program ever freezes for 3 s, the Pico restarts itself.

## Code layout (`src/`)

| File | What it does |
|---|---|
| `main.cpp` | Hardware set-up and the main loop: reads the sensor and buttons, then hands everything to the app |
| `app.cpp` | The device's behaviour: screens (start-up, main, setpoint), timers, alarm, status text |
| `ui.cpp`, `splash.cpp`, `draw.hpp` | Drawing: the main and setpoint screens, the start-up animation (badge, then candle scene), and helpers |
| `logo.cpp` | The Holme Valley Hygge badge and mark (hills and pines), used at start-up and on the jar label |
| `palette.cpp` | The colour scale and smooth colour fading |
| `alarm.cpp`, `stopwatch.hpp`, `buttons.cpp` | "At temperature" logic, the timers, and button gestures (tap, hold, repeat, X+Y combo) |
| `temperature.cpp` | Non-blocking DS18B20 reads, coping with an unplugged probe |
| `settings.cpp` | Settings in the last 4 KB of flash, with a magic number, version and CRC |
| `buzzer.cpp` | PWM piezo driver; it does nothing while `BUZZER_PIN` is −1 |
| `config.hpp` | Every pin, temperature and timing value in one place |

The app, screens, colours, alarm and buttons don't touch the hardware, so they also compile on a PC.

**Adding a buzzer:** wire a piezo between GP22 (pin 29) and GND (pin 28), set `BUZZER_PIN = 22` in `config.hpp`, and rebuild.

**Later, hotplate control:** a PID controller driving a relay would sit in `app.cpp`, alongside the alarm, using the same temperature and setpoint. GP26 is noted in `config.hpp` for the relay.

## Building

Needs the Pico SDK (developed with 1.5.1), [pimoroni-pico](https://github.com/pimoroni/pimoroni-pico), the Arm GNU toolchain, CMake and Ninja. The SDK paths default to `C:/VSARM/...`; override them with `-DPICO_SDK_PATH=` and `-DPIMORONI_PICO_PATH=` or environment variables.

```sh
git submodule update --init
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

**To install:** hold BOOTSEL while plugging the Pico in, or open its USB serial port at 1200 baud. Then copy `build/wax-watch.uf2` to the `RPI-RP2` drive.

## PC preview

`tools/preview/build.sh [output folder]` compiles the app and screens with a PC compiler (e.g. MSYS2 mingw64 g++) and writes PNG screenshots of simulated scenarios: start-up, warming, alarm, cooling, no probe and setpoint mode. Use it to check UI changes before installing.
