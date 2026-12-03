// Copy this file to secrets.hpp (which git ignores) and fill it in.
// Never commit secrets.hpp: the repository is public.
#pragma once

namespace secrets
{
  // Home Wi-Fi (2.4 GHz: the Pico W has no 5 GHz)
  constexpr const char *WIFI_SSID = "";
  constexpr const char *WIFI_PASSWORD = "";

  // Home Assistant: its IP address (or a host name your router resolves),
  // port, and the ID of the webhook the Wax Watch automation listens on.
  constexpr const char *HA_HOST = "";
  constexpr int HA_PORT = 8123;
  constexpr const char *HA_WEBHOOK_ID = "";
}
