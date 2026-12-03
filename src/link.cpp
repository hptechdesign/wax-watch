#include "link.hpp"
#include "config.hpp"

#if __has_include("secrets.hpp")
#include "secrets.hpp"
#else
#include "secrets.example.hpp"
#endif

#include <cstdio>
#include <cstring>

#include "pico/cyw43_arch.h"
#include "lwip/dns.h"
#include "lwip/ip_addr.h"
#include "lwip/tcp.h"

namespace
{
  bool chip_ok = false;
  bool set_up = false;
  bool joining = false;
  uint32_t join_started = 0;

  // Host address (resolved once)
  ip_addr_t host_ip;
  bool host_known = false;
  bool dns_busy = false;

  // The request in flight
  struct Request
  {
    bool busy = false;
    tcp_pcb *pcb = nullptr;
    char data[700];
    int len = 0;
    uint32_t started = 0;
    char head[16]; // start of the reply: "HTTP/1.1 200"
    int head_len = 0;
  } req;

  uint32_t last_ok = 0;   // last time Home Assistant answered 200
  bool ever_ok = false;
  bool last_failed = false;

  bool wifi_up()
  {
    return chip_ok && cyw43_tcpip_link_status(&cyw43_state, CYW43_ITF_STA) == CYW43_LINK_UP;
  }

  void finish(bool ok)
  {
    req.busy = false;
    req.pcb = nullptr;
    if (ok)
    {
      last_ok = to_ms_since_boot(get_absolute_time());
      ever_ok = true;
    }
    last_failed = !ok;
  }

  void close_pcb(tcp_pcb *pcb)
  {
    tcp_arg(pcb, nullptr);
    tcp_recv(pcb, nullptr);
    tcp_err(pcb, nullptr);
    if (tcp_close(pcb) != ERR_OK)
      tcp_abort(pcb);
  }

  void on_err(void *, err_t)
  {
    // the pcb is already freed
    if (req.busy)
      finish(false);
  }

  err_t on_recv(void *, tcp_pcb *pcb, pbuf *p, err_t)
  {
    if (!p)
    {
      // the server closed the connection
      bool ok = req.head_len >= 12 && std::strncmp(req.head + 9, "200", 3) == 0;
      close_pcb(pcb);
      finish(ok);
      return ERR_OK;
    }
    for (pbuf *q = p; q && req.head_len < (int)sizeof(req.head) - 1; q = q->next)
    {
      int n = q->len;
      if (n > (int)sizeof(req.head) - 1 - req.head_len)
        n = sizeof(req.head) - 1 - req.head_len;
      std::memcpy(req.head + req.head_len, q->payload, n);
      req.head_len += n;
    }
    req.head[req.head_len] = 0;
    tcp_recved(pcb, p->tot_len);
    pbuf_free(p);
    if (req.head_len >= 12)
    {
      // got the status line: that's all we need
      bool ok = std::strncmp(req.head + 9, "200", 3) == 0;
      close_pcb(pcb);
      finish(ok);
    }
    return ERR_OK;
  }

  err_t on_connected(void *, tcp_pcb *pcb, err_t err)
  {
    if (err != ERR_OK)
    {
      close_pcb(pcb);
      finish(false);
      return ERR_OK;
    }
    if (tcp_write(pcb, req.data, req.len, TCP_WRITE_FLAG_COPY) != ERR_OK)
    {
      close_pcb(pcb);
      finish(false);
      return ERR_OK;
    }
    tcp_output(pcb);
    return ERR_OK;
  }

  void start_connect()
  {
    req.pcb = tcp_new_ip_type(IP_GET_TYPE(&host_ip));
    if (!req.pcb)
    {
      finish(false);
      return;
    }
    tcp_arg(req.pcb, nullptr);
    tcp_recv(req.pcb, on_recv);
    tcp_err(req.pcb, on_err);
    if (tcp_connect(req.pcb, &host_ip, secrets::HA_PORT, on_connected) != ERR_OK)
    {
      close_pcb(req.pcb);
      finish(false);
    }
  }

  void on_dns(const char *, const ip_addr_t *ip, void *)
  {
    dns_busy = false;
    if (ip)
    {
      host_ip = *ip;
      host_known = true;
      if (req.busy && !req.pcb)
        start_connect();
    }
    else if (req.busy)
      finish(false);
  }
}

// Print Wi-Fi status changes over USB, for diagnosing a failed join
static void log_status(int st)
{
  static int last = 1000;
  if (st == last)
    return;
  last = st;
  const char *why = st == CYW43_LINK_UP      ? "connected"
                    : st == CYW43_LINK_JOIN    ? "joined, waiting for an IP address"
                    : st == CYW43_LINK_NOIP    ? "joined, no IP address yet"
                    : st == CYW43_LINK_DOWN    ? "not connected"
                    : st == CYW43_LINK_FAIL    ? "join failed"
                    : st == CYW43_LINK_NONET   ? "network not found (name, or 5 GHz only?)"
                    : st == CYW43_LINK_BADAUTH ? "wrong password, or WPA3-only"
                                               : "unknown";
  printf("\nWi-Fi: %s (%d)", why, st);
}

void ha::begin()
{
  set_up = secrets::WIFI_SSID[0] && secrets::HA_HOST[0] && secrets::HA_WEBHOOK_ID[0];
  if (cyw43_arch_init_with_country(CYW43_COUNTRY_UK) != 0)
  {
    printf("\nNo Wi-Fi chip");
    return;
  }
  chip_ok = true;
  if (!set_up)
  {
    printf("\nWi-Fi not set up (secrets.hpp)");
    return;
  }
  cyw43_arch_enable_sta_mode();
  host_known = ipaddr_aton(secrets::HA_HOST, &host_ip) != 0;
}

void ha::poll(uint32_t now_ms)
{
  if (!chip_ok)
    return;
  cyw43_arch_poll();
  if (!set_up)
    return;

  // Join (and re-join) the Wi-Fi
  if (!wifi_up())
  {
    int st = cyw43_tcpip_link_status(&cyw43_state, CYW43_ITF_STA);
    log_status(st);
    bool failed = st < 0 || st == CYW43_LINK_DOWN;
    if (!joining || (failed && now_ms - join_started >= cfg::WIFI_RETRY_MS) ||
        now_ms - join_started >= 2 * cfg::WIFI_RETRY_MS)
    {
      cyw43_arch_wifi_connect_async(secrets::WIFI_SSID, secrets::WIFI_PASSWORD, CYW43_AUTH_WPA2_AES_PSK);
      joining = true;
      join_started = now_ms;
    }
  }
  else
    log_status(CYW43_LINK_UP);

  // Give up on a request that's taking too long
  if (req.busy && now_ms - req.started >= cfg::HTTP_TIMEOUT_MS)
  {
    if (req.pcb)
    {
      tcp_arg(req.pcb, nullptr);
      tcp_recv(req.pcb, nullptr);
      tcp_err(req.pcb, nullptr);
      tcp_abort(req.pcb);
    }
    finish(false);
  }
}

LinkState ha::state(uint32_t now_ms)
{
  if (!chip_ok)
    return LinkState::NoChip;
  if (!set_up)
    return LinkState::NotSetUp;
  if (!wifi_up())
    return LinkState::Joining;
  if (ever_ok && !last_failed && now_ms - last_ok < cfg::HA_OK_FOR_MS)
    return LinkState::OK;
  return LinkState::NoHA;
}

bool ha::ready()
{
  return chip_ok && set_up && wifi_up() && !req.busy && !dns_busy;
}

bool ha::disabled()
{
  return !chip_ok || !set_up;
}

void ha::post(const char *json, uint32_t now_ms)
{
  if (!ready())
    return;
  int body = (int)std::strlen(json);
  req.len = snprintf(req.data, sizeof(req.data),
                     "POST /api/webhook/%s HTTP/1.1\r\n"
                     "Host: %s:%d\r\n"
                     "Content-Type: application/json\r\n"
                     "Content-Length: %d\r\n"
                     "Connection: close\r\n\r\n%s",
                     secrets::HA_WEBHOOK_ID, secrets::HA_HOST, secrets::HA_PORT, body, json);
  if (req.len <= 0 || req.len >= (int)sizeof(req.data))
    return; // too big: drop it
  req.busy = true;
  req.pcb = nullptr;
  req.started = now_ms;
  req.head_len = 0;

  if (host_known)
  {
    start_connect();
    return;
  }
  // a host name: look it up first
  err_t e = dns_gethostbyname(secrets::HA_HOST, &host_ip, on_dns, nullptr);
  if (e == ERR_OK)
  {
    host_known = true;
    start_connect();
  }
  else if (e == ERR_INPROGRESS)
    dns_busy = true;
  else
    finish(false);
}
