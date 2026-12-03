// Wi-Fi link to Home Assistant (Pico W only). Each message is a small JSON
// document POSTed to a Home Assistant webhook; Home Assistant sends the phone
// alerts and switches the hob's smart plug.
//
// Everything is non-blocking: call poll() every frame.
#pragma once

#include <cstdint>

#include "linkstate.hpp"

namespace ha
{
  // Start the Wi-Fi chip (takes up to a second; call before the watchdog
  // starts) and begin joining the network.
  void begin();

  void poll(uint32_t now_ms);

  LinkState state(uint32_t now_ms);

  // Ready for the next message (on Wi-Fi and no request in flight)
  bool ready();

  // Will never be able to send (no chip, or not set up): drop messages
  bool disabled();

  // Send one JSON message (only when ready())
  void post(const char *json, uint32_t now_ms);
}
