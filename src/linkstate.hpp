// State of the Wi-Fi link to Home Assistant, as shown on screen. The link
// itself (link.cpp) needs the Pico W hardware; this header doesn't.
#pragma once

#include <cstdint>

enum class LinkState : uint8_t
{
  NoChip,   // no Wi-Fi chip (not a Pico W)
  NotSetUp, // no Wi-Fi details in secrets.hpp
  Joining,  // connecting to Wi-Fi
  NoHA,     // on Wi-Fi, but Home Assistant isn't answering
  OK,       // messages are getting through
};
