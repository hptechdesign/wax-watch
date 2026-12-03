#!/bin/sh
# Builds and runs the PC preview; screenshots go to the folder given (default: preview-out).
# Needs a PC C++ compiler (e.g. MSYS2 mingw64 g++) and pimoroni-pico.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT="$HERE/../.."
PIM=${PIMORONI_PICO_PATH:-C:/VSARM/pimoroni-pico}
OUT=${1:-$ROOT/preview-out}
mkdir -p "$OUT"
g++ -std=gnu++17 -D_USE_MATH_DEFINES -O1 -w -I"$HERE/stub" -I"$PIM" -I"$ROOT/src" \
  "$HERE/preview.cpp" "$ROOT"/src/app.cpp "$ROOT"/src/batch.cpp "$ROOT"/src/heater.cpp "$ROOT"/src/menu.cpp "$ROOT"/src/settings_values.cpp "$ROOT"/src/buttons.cpp \
  "$ROOT"/src/palette.cpp "$ROOT"/src/splash.cpp "$ROOT"/src/logo.cpp "$ROOT"/src/ui.cpp \
  "$PIM"/libraries/pico_graphics/pico_graphics.cpp "$PIM"/libraries/pico_graphics/pico_graphics_pen_rgb565.cpp \
  "$PIM"/libraries/pico_graphics/types.cpp "$PIM"/libraries/bitmap_fonts/bitmap_fonts.cpp \
  "$PIM"/libraries/hershey_fonts/hershey_fonts.cpp "$PIM"/libraries/hershey_fonts/hershey_fonts_data.cpp \
  -o "$OUT/preview.exe"
"$OUT/preview.exe" "$OUT"
