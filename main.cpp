#include <string.h>
#include <math.h>
#include <vector>
#include <cstdlib>
#include <cstddef>
#include <cmath>
#include "pico/stdlib.h"
#include "libraries/pico_display_2/pico_display_2.hpp"
#include "drivers/st7789/st7789.hpp"
#include "libraries/pico_graphics/pico_graphics.hpp"
#include "hardware/watchdog.h"

#include "rgbled.hpp"
#include "button.hpp"

#include "stdio.h"

#include "hardware/gpio.h"
#include "modules/pico-onewire/api/one_wire.h"
#include "font8_data.hpp"
#include "font14_outline_data.hpp"

#include "hardware/flash.h"
#include "hardware/sync.h"
#include "crc.h"

using namespace pimoroni;

#define rowHeight 20
#define valOffset 250

// ---------------------------------------------------------------------------
// Settings storage
// The settings live in the LAST 4 KB sector of the flash chip, well away from
// the program (which starts at offset 0). Flash rules: erase whole 4 KB
// sectors, program whole 256-byte pages, with interrupts off while doing it.
// ---------------------------------------------------------------------------
#define SETTINGS_FLASH_OFFSET (PICO_FLASH_SIZE_BYTES - FLASH_SECTOR_SIZE)
#define SETTINGS_MAGIC 0x57415857u // "WAXW"
#define SETTINGS_VERSION 1
#define SETPOINT_MIN 0.0f
#define SETPOINT_MAX 100.0f
#define SETPOINT_DEFAULT 50.0f
#define SAVE_DELAY_MS 3000      // save once the buttons have been left alone this long
#define WATCHDOG_TIMEOUT_MS 3000 // restart if the main loop freezes for this long

typedef struct
{
  uint32_t magic;    // SETTINGS_MAGIC: tells real settings from blank/old flash
  uint16_t version;  // SETTINGS_VERSION: lets later versions add fields safely
  uint16_t reserved; // keep alignment
  float setpoint;    // pour setpoint, degrees C
  float spare[4];    // room for future settings (e.g. a second setpoint)
  uint16_t crc;      // CRC-16 over everything above
} settings_t;

ST7789 st7789(320, 240, ROTATE_0, false, get_spi_pins(BG_SPI_FRONT));
PicoGraphics_PenRGB332 graphics(st7789.width, st7789.height, nullptr);

RGBLED led(PicoDisplay2::LED_R, PicoDisplay2::LED_G, PicoDisplay2::LED_B);

void toggle_rVal(void);

Button button_a(PicoDisplay2::A);
Button button_b(PicoDisplay2::B);
Button button_x(PicoDisplay2::X);
Button button_y(PicoDisplay2::Y);

static char printBuf[256];
bool toggle_led = false;
static uint8_t rVal = 0;
static Point text_location(0, 0);

static float setPoint{50};
static float currentTemperature{0};

bool button_a_pressed = false;
bool button_b_pressed = false;
bool button_x_pressed = false;
bool button_y_pressed = false;

typedef struct
{
  int red;
  int green;
  int blue;
} RGB_t;

static_assert(sizeof(settings_t) <= FLASH_PAGE_SIZE, "settings must fit in one flash page");

static float clamp_setpoint(float sp)
{
  if (sp < SETPOINT_MIN)
    return SETPOINT_MIN;
  if (sp > SETPOINT_MAX)
    return SETPOINT_MAX;
  return sp;
}

static uint16_t settings_crc(const settings_t *s)
{
  return crcSlow(reinterpret_cast<const unsigned char *>(s), offsetof(settings_t, crc));
}

// Read the setpoint saved in flash. Falls back to the default if the sector is
// blank, was written by older firmware, or fails its check.
float load_setpoint()
{
  // Flash is memory-mapped at XIP_BASE, so it can be read directly
  const settings_t *saved = reinterpret_cast<const settings_t *>(XIP_BASE + SETTINGS_FLASH_OFFSET);

  if (saved->magic != SETTINGS_MAGIC || saved->version != SETTINGS_VERSION ||
      saved->crc != settings_crc(saved) || std::isnan(saved->setpoint))
  {
    printf("\nNo valid saved settings, using default %.1f C", SETPOINT_DEFAULT);
    return SETPOINT_DEFAULT;
  }

  printf("\nLoaded setpoint %.1f C", saved->setpoint);
  return clamp_setpoint(saved->setpoint);
}

// Write the setpoint to flash. Only called after the buttons have been left
// alone for a while, and only if the value changed, to spare the flash.
void save_setpoint(float setpoint)
{
  // Build a whole page: blank (0xFF) apart from the settings
  static uint8_t page[FLASH_PAGE_SIZE];
  memset(page, 0xFF, sizeof(page));

  settings_t s;
  memset(&s, 0, sizeof(s));
  s.magic = SETTINGS_MAGIC;
  s.version = SETTINGS_VERSION;
  s.setpoint = clamp_setpoint(setpoint);
  s.crc = settings_crc(&s);
  memcpy(page, &s, sizeof(s));

  // The program runs from flash, so nothing else may touch it meanwhile
  uint32_t ints = save_and_disable_interrupts();
  flash_range_erase(SETTINGS_FLASH_OFFSET, FLASH_SECTOR_SIZE);
  flash_range_program(SETTINGS_FLASH_OFFSET, page, FLASH_PAGE_SIZE);
  restore_interrupts(ints);

  printf("\nSaved setpoint %.1f C", s.setpoint);
}

// Change the setpoint from a button press, keeping it in range. The save
// itself happens later (see SAVE_DELAY_MS in the main loop).
static absolute_time_t last_change;
static bool unsaved_change = false;

static void change_setpoint(float delta)
{
  float updated = clamp_setpoint(setPoint + delta);
  if (updated != setPoint)
  {
    setPoint = updated;
    unsaved_change = true;
    last_change = get_absolute_time();
  }
}

static bool ready = true;

int main()
{
  stdio_init_all();

  if (watchdog_caused_reboot())
  {
    printf("\nRestarted by the watchdog (the program had frozen)");
  }
  One_wire one_wire(2); // GP2
  one_wire.init();
  rom_address_t address{};
  static repeating_timer_t timer;

  st7789.set_backlight(255);

  printf("\nBegin main loop");
  led.set_brightness(64);

  // Define RGB values for a gradient from blue to dark violet
  RGB_t gradient[] = {
      {0, 0, 255},    // Blue
      {30, 144, 255}, // Dodger Blue
      {0, 255, 0},    // Lime Green
      {255, 255, 0},  // Yellow
      {255, 165, 0},  // Orange
      {255, 69, 0},   // Red-Orange
      {255, 0, 0},    // Red
      {128, 0, 0},    // Maroon
      {139, 0, 139},  // Dark Magenta
      {148, 0, 211}   // Dark Violet
  };

  // Calculate the number of shades between Blue and Dark Violet
  const int numShades = 100;

  // Create an array to store the gradient colors
  RGB_t gradientShades[numShades];

  // Calculate intermediate colors
  for (int i = 0; i < numShades; ++i)
  {
    double ratio = static_cast<double>(i) / (numShades - 1);
    int index1 = static_cast<int>(std::floor(ratio * 9));
    int index2 = std::min(index1 + 1, 9);

    double weight2 = ratio * 9 - index1;
    double weight1 = 1 - weight2;

    gradientShades[i].red = static_cast<int>(gradient[index1].red * weight1 + gradient[index2].red * weight2);
    gradientShades[i].green = static_cast<int>(gradient[index1].green * weight1 + gradient[index2].green * weight2);
    gradientShades[i].blue = static_cast<int>(gradient[index1].blue * weight1 + gradient[index2].blue * weight2);
  }

  // Load the setpoint from non-volatile memory
  setPoint = load_setpoint();
  float savedSetPoint = setPoint;

  // Start the watchdog: if the loop below stops feeding it for
  // WATCHDOG_TIMEOUT_MS, the Pico restarts itself (pauses while debugging)
  watchdog_enable(WATCHDOG_TIMEOUT_MS, true);

  while (true)
  {
    // Feed the watchdog: the loop is still running
    watchdog_update();

    // Save the setpoint once the buttons have been left alone for a while
    if (unsaved_change && absolute_time_diff_us(last_change, get_absolute_time()) > SAVE_DELAY_MS * 1000)
    {
      unsaved_change = false;
      if (setPoint != savedSetPoint)
      {
        save_setpoint(setPoint);
        savedSetPoint = setPoint;
      }
    }

    // Get the current temperature
    one_wire.single_device_read_rom(address);
    one_wire.convert_temperature(address, false, false);
    currentTemperature = one_wire.temperature(address);

    // Calculate the index in the gradient array based on the temperature
    int index = static_cast<int>((currentTemperature * (numShades - 1)) / 100.0);

    // Clip index to the valid range
    index = std::max(0, std::min(index, numShades - 1));

    // Create a pen with the RGB values from the selected index
    Pen BG = graphics.create_pen(gradientShades[index].red, gradientShades[index].green, gradientShades[index].blue);

    // Set the background colour
    graphics.set_pen(BG);

    // Set the pen colour
    // Choose a text color that contrasts well with the background
    // You can use a simple formula based on the brightness of the background color
    int brightness = (gradientShades[index].red + gradientShades[index].green + gradientShades[index].blue) / 3;
    int textRed = (brightness > 128) ? 0 : 255;
    int textGreen = (brightness > 128) ? 0 : 255;
    int textBlue = (brightness > 128) ? 0 : 255;

    Pen TEXT_COLOUR = graphics.create_pen(textRed, textGreen, textBlue);
    // Clear the graphics
    graphics.clear();

    // Check if the currentTemperature is within 2 degrees of setPoint
    int withinTwoDegrees = (currentTemperature >= setPoint - 2 && currentTemperature <= setPoint + 2);

    ready = withinTwoDegrees ? true : false;

    if (ready)
    {
      led.set_rgb(gradient[index].red, gradient[index].green, gradient[index].blue);
    }
    else
    {
      led.set_rgb(0, 0, 0);
    }

    // Check for button presses
    if (button_a.raw() && !button_a_pressed)
    {
      button_a_pressed = true;
      change_setpoint(-5.0f);
    }
    else if (!button_a.raw())
    {
      button_a_pressed = false;
    }

    if (button_b.raw() && !button_b_pressed)
    {
      button_b_pressed = true;
      change_setpoint(-1.0f);
    }
    else if (!button_b.raw())
    {
      button_b_pressed = false;
    }

    if (button_x.raw() && !button_x_pressed)
    {
      button_x_pressed = true;
      change_setpoint(+5.0f);
    }
    else if (!button_x.raw())
    {
      button_x_pressed = false;
    }

    if (button_y.raw() && !button_y_pressed)
    {
      button_y_pressed = true;
      change_setpoint(+1.0f);
    }
    else if (!button_y.raw())
    {
      button_y_pressed = false;
    }

    graphics.set_pen(TEXT_COLOUR);

    text_location.x += 48;
    graphics.set_font(&font8);
    graphics.text("--- Wax Melt Monitor ---", text_location, 320, 2);
    text_location.x -= 48;

    graphics.set_font(&font14_outline);
    text_location.y += rowHeight * 5;
    text_location.x += 130;
    snprintf(printBuf, 256, "%3.1f C", currentTemperature);
    graphics.text(printBuf, text_location, 320);
    text_location.x -= 130;

    text_location.y += rowHeight * 5;
    text_location.x += 20;
    graphics.set_font(&font8);
    snprintf(printBuf, 256, "Set point: %3.1f C", setPoint);
    graphics.text(printBuf, text_location, 320);
    text_location.x -= 20;

    text_location.y -= rowHeight * 10;

    sleep_ms(50);

    // update screen
    st7789.update(&graphics);
  }

  return 0;
}
