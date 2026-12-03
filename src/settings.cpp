// Settings storage in the LAST 4 KB sector of the flash chip, well away from
// the program (which starts at offset 0).
//
// Flash rules on the RP2040: erase whole 4 KB sectors, program whole 256-byte
// pages, and nothing may run from flash meanwhile (interrupts off).

#include "settings.hpp"
#include "config.hpp"
#include "crc.h"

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

  // Version 1 (firmware 1.x/2.x): the pour temperature only
  struct StoredV1
  {
    uint32_t magic;
    uint16_t version; // 1
    uint16_t reserved;
    float setpoint;
    float spare[4];
    uint16_t crc;
  };

  // Version 2 (firmware 3.x)
  struct StoredV2
  {
    uint32_t magic;
    uint16_t version; // 2
    uint16_t reserved;
    float pour_temp; // same place as v1's setpoint
    float melt_temp;
    int8_t ready_offset;
    int8_t stir_min;
    uint8_t phone_alerts;
    uint8_t hob_mode;
    int16_t hold_max_min;
    int16_t spare16;
    float spare[4]; // room for future settings
    uint16_t crc;
  };
  static_assert(sizeof(StoredV2) <= FLASH_PAGE_SIZE, "settings must fit in one flash page");

  template <typename T>
  uint16_t checksum(const T *s)
  {
    return crcSlow(reinterpret_cast<const unsigned char *>(s), offsetof(T, crc));
  }
}

Settings settings::load()
{
  // Flash is memory-mapped at XIP_BASE, so it can be read directly
  const uint8_t *flash = reinterpret_cast<const uint8_t *>(XIP_BASE + FLASH_OFFSET);
  const StoredV2 *v2 = reinterpret_cast<const StoredV2 *>(flash);
  const StoredV1 *v1 = reinterpret_cast<const StoredV1 *>(flash);
  Settings s = Settings::defaults();

  if (v2->magic == MAGIC && v2->version == 2 && v2->crc == checksum(v2))
  {
    s.pour_temp = v2->pour_temp;
    s.melt_temp = v2->melt_temp;
    s.ready_offset = v2->ready_offset;
    s.stir_min = v2->stir_min;
    s.phone_alerts = v2->phone_alerts != 0;
    s.hob_mode = (HobMode)v2->hob_mode;
    s.hold_max_min = v2->hold_max_min;
    printf("\nLoaded settings");
  }
  else if (v1->magic == MAGIC && v1->version == 1 && v1->crc == checksum(v1))
  {
    s.pour_temp = v1->setpoint; // keep the pour temperature from version 2.x
    printf("\nLoaded pour temperature from older settings");
  }
  else
    printf("\nNo valid saved settings, using defaults");
  s.clamp();
  return s;
}

void settings::save(const Settings &in)
{
  Settings s = in;
  s.clamp();

  // Build a whole page: blank (0xFF) apart from the settings
  static uint8_t page[FLASH_PAGE_SIZE];
  memset(page, 0xFF, sizeof(page));

  StoredV2 st;
  memset(&st, 0, sizeof(st));
  st.magic = MAGIC;
  st.version = 2;
  st.pour_temp = s.pour_temp;
  st.melt_temp = s.melt_temp;
  st.ready_offset = (int8_t)s.ready_offset;
  st.stir_min = (int8_t)s.stir_min;
  st.phone_alerts = s.phone_alerts ? 1 : 0;
  st.hob_mode = (uint8_t)s.hob_mode;
  st.hold_max_min = (int16_t)s.hold_max_min;
  st.crc = checksum(&st);
  memcpy(page, &st, sizeof(st));

  // The program runs from flash, so nothing else may touch it meanwhile
  uint32_t ints = save_and_disable_interrupts();
  flash_range_erase(FLASH_OFFSET, FLASH_SECTOR_SIZE);
  flash_range_program(FLASH_OFFSET, page, FLASH_PAGE_SIZE);
  restore_interrupts(ints);

  printf("\nSaved settings");
}
