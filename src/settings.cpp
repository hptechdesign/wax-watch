// Settings storage in the LAST 4 KB sector of the flash chip, well away from
// the program (which starts at offset 0).
//
// Flash rules on the RP2040: erase whole 4 KB sectors, program whole 256-byte
// pages, and nothing may run from flash meanwhile (interrupts off).
//
// The layout is the same as firmware version 1.x (commit 332b07f), so a
// setpoint saved by that version is kept.

#include "settings.hpp"
#include "config.hpp"
#include "crc.h"

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>

#include "pico/stdlib.h"
#include "hardware/flash.h"
#include "hardware/sync.h"

namespace
{
  constexpr uint32_t FLASH_OFFSET = PICO_FLASH_SIZE_BYTES - FLASH_SECTOR_SIZE;
  constexpr uint32_t MAGIC = 0x57415857u; // "WAXW"
  constexpr uint16_t VERSION = 1;

  struct Stored
  {
    uint32_t magic;    // MAGIC: tells real settings from blank/old flash
    uint16_t version;  // VERSION: lets later versions add fields safely
    uint16_t reserved; // keep alignment
    float setpoint;    // pour setpoint, degrees C
    float spare[4];    // room for future settings
    uint16_t crc;      // CRC-16 over everything above
  };
  static_assert(sizeof(Stored) <= FLASH_PAGE_SIZE, "settings must fit in one flash page");

  uint16_t checksum(const Stored *s)
  {
    return crcSlow(reinterpret_cast<const unsigned char *>(s), offsetof(Stored, crc));
  }

  float clamp_setpoint(float sp)
  {
    if (std::isnan(sp))
      return cfg::SETPOINT_DEFAULT;
    if (sp < cfg::SETPOINT_MIN)
      return cfg::SETPOINT_MIN;
    if (sp > cfg::SETPOINT_MAX)
      return cfg::SETPOINT_MAX;
    return sp;
  }
}

Settings settings::load()
{
  // Flash is memory-mapped at XIP_BASE, so it can be read directly
  const Stored *saved = reinterpret_cast<const Stored *>(XIP_BASE + FLASH_OFFSET);

  if (saved->magic != MAGIC || saved->version != VERSION || saved->crc != checksum(saved))
  {
    printf("\nNo valid saved settings, using defaults");
    return Settings{cfg::SETPOINT_DEFAULT};
  }

  Settings s{clamp_setpoint(saved->setpoint)};
  printf("\nLoaded setpoint %.1f C", s.setpoint);
  return s;
}

void settings::save(const Settings &s)
{
  // Build a whole page: blank (0xFF) apart from the settings
  static uint8_t page[FLASH_PAGE_SIZE];
  memset(page, 0xFF, sizeof(page));

  Stored st;
  memset(&st, 0, sizeof(st));
  st.magic = MAGIC;
  st.version = VERSION;
  st.setpoint = clamp_setpoint(s.setpoint);
  st.crc = checksum(&st);
  memcpy(page, &st, sizeof(st));

  // The program runs from flash, so nothing else may touch it meanwhile
  uint32_t ints = save_and_disable_interrupts();
  flash_range_erase(FLASH_OFFSET, FLASH_SECTOR_SIZE);
  flash_range_program(FLASH_OFFSET, page, FLASH_PAGE_SIZE);
  restore_interrupts(ints);

  printf("\nSaved setpoint %.1f C", st.setpoint);
}
