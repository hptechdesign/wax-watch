// PC preview: runs the real app and screen code with simulated temperatures
// and buttons, and writes PNG screenshots. Build with build.sh.
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "libraries/pico_graphics/pico_graphics.hpp"
#include "app.hpp"
#include "config.hpp"
#include "settings.hpp"
#include "linkstate.hpp"

using namespace pimoroni;

// ---- minimal PNG writer (uncompressed deflate blocks) ----
static uint32_t crc_table[256];
static void crc_init() { for (uint32_t n = 0; n < 256; n++) { uint32_t c = n; for (int k = 0; k < 8; k++) c = c & 1 ? 0xedb88320u ^ (c >> 1) : c >> 1; crc_table[n] = c; } }
static uint32_t crc(const uint8_t *b, size_t n, uint32_t c = 0xffffffffu) { for (size_t i = 0; i < n; i++) c = crc_table[(c ^ b[i]) & 0xff] ^ (c >> 8); return c; }
static void be32(std::vector<uint8_t> &v, uint32_t x) { v.push_back(x >> 24); v.push_back(x >> 16); v.push_back(x >> 8); v.push_back(x); }
static void chunk(FILE *f, const char *type, const std::vector<uint8_t> &data) {
  std::vector<uint8_t> v; be32(v, data.size()); v.insert(v.end(), type, type + 4); v.insert(v.end(), data.begin(), data.end());
  uint32_t c = crc(v.data() + 4, v.size() - 4) ^ 0xffffffffu; be32(v, c); fwrite(v.data(), 1, v.size(), f);
}
static void write_png(const char *path, const uint8_t *rgb, int w, int h) {
  std::vector<uint8_t> raw; for (int y = 0; y < h; y++) { raw.push_back(0); raw.insert(raw.end(), rgb + y * w * 3, rgb + (y + 1) * w * 3); }
  std::vector<uint8_t> z = {0x78, 0x01}; size_t pos = 0;
  while (pos < raw.size()) { size_t n = std::min<size_t>(65535, raw.size() - pos); z.push_back(pos + n == raw.size()); z.push_back(n & 0xff); z.push_back(n >> 8); z.push_back(~n & 0xff); z.push_back((~n >> 8) & 0xff); z.insert(z.end(), raw.begin() + pos, raw.begin() + pos + n); pos += n; }
  uint32_t a = 1, b = 0; for (uint8_t c : raw) { a = (a + c) % 65521; b = (b + a) % 65521; } be32(z, (b << 16) | a);
  FILE *f = fopen(path, "wb"); const uint8_t sig[8] = {137, 80, 78, 71, 13, 10, 26, 10}; fwrite(sig, 1, 8, f);
  std::vector<uint8_t> ihdr; be32(ihdr, w); be32(ihdr, h); ihdr.insert(ihdr.end(), {8, 2, 0, 0, 0}); chunk(f, "IHDR", ihdr); chunk(f, "IDAT", z); chunk(f, "IEND", {}); fclose(f);
}

static PicoGraphics_PenRGB565 g(320, 240, nullptr);
static std::string outdir;

static void shot(const char *name) {
  std::vector<uint8_t> rgb(320 * 240 * 3);
  const uint16_t *fb = (const uint16_t *)g.frame_buffer;
  for (int i = 0; i < 320 * 240; i++) { RGB c(fb[i]); rgb[i * 3] = c.r; rgb[i * 3 + 1] = c.g; rgb[i * 3 + 2] = c.b; }
  write_png((outdir + "/" + name + ".png").c_str(), rgb.data(), 320, 240);
  printf("wrote %s\n", name);
}

struct Sim {
  App app;
  ButtonGestures gestures;
  uint32_t now = 0, next_reading = 800;
  float temp = 20; float rate_per_s = 0; bool probe = true;
  LinkState link = LinkState::OK;
  explicit Sim(Settings st = Settings::defaults()) : app(st, 0) {}
  void run(uint32_t ms, uint8_t buttons = 0) {
    for (uint32_t t = 0; t < ms; t += cfg::FRAME_MS) {
      now += cfg::FRAME_MS; temp += rate_per_s * cfg::FRAME_MS / 1000.0f;
      bool nr = false; if (probe && now >= next_reading) { nr = true; next_reading = now + 800; }
      ButtonEvents ev = gestures.update(buttons, now);
      app.update(now, ev, probe, temp, nr, link);
      char msg[400]; while (app.take_message(msg, sizeof msg)) { if (strstr(msg, "\"event\"") && !strstr(msg, "\"event\":\"none\"")) printf("  HA <- %s\n", msg); }
    }
    app.draw(g);
  }
  void tap(int b) { run(100, 1 << b); run(100); }
  void hold(int b) { run(1200, 1 << b); run(100); }
  void skip_splash() { tap(BTN_A); run(500); }
};

int main(int argc, char **argv) {
  crc_init(); outdir = argc > 1 ? argv[1] : ".";
  { Sim s; s.temp = 24; s.rate_per_s = 0.05f;
    s.run(300); shot("01-splash-logo-in"); s.run(900); shot("02-splash-logo"); s.run(1100); shot("03-splash-candle-lighting"); s.run(900); shot("04-splash-candle"); s.run(1100); shot("04b-splash-title"); s.run(800); shot("04c-splash-fade");
    s.run(3000); shot("05-heating-cold");
    s.tap(BTN_B); s.run(40000); shot("06-heating-timer"); }
  // A whole batch, no hob control
  { Sim s; s.temp = 70; s.rate_per_s = 0.06f; s.skip_splash(); s.run(20000); shot("07-heating-70");
    while (s.temp < 84.2f) s.run(1000); s.run(600); shot("08-melted-alert");
    s.tap(BTN_Y); s.run(500); shot("09-add-fragrance");
    s.rate_per_s = 0; s.tap(BTN_A); s.run(30000); shot("10-stirring");
    s.rate_per_s = -0.02f; s.run(95000); shot("11-stir-done-alert");
    s.tap(BTN_Y); s.run(60000); shot("12-cooling");
    while (s.temp > 65.5f) s.run(1000); s.run(1000); shot("13-get-ready");
    while (s.temp > 63.0f) s.run(500); s.run(1500); shot("14-pour-now-alert");
    s.tap(BTN_Y); s.run(20000); shot("15-pour");
    while (s.temp > 58.5f) s.run(1000); s.run(2000); s.tap(BTN_Y); shot("16-too-cool"); }
  // Hob control on: heating with the hob, and holding the pour temperature
  { Settings st = Settings::defaults(); st.hob_mode = HobMode::HeatHold;
    Sim s(st); s.temp = 30; s.rate_per_s = 0.05f; s.skip_splash(); s.run(5000); shot("17-hob-press-heat-on");
    s.tap(BTN_A); s.run(5000); shot("18-hob-heating");
    s.run(600000); shot("18b-hob-holding-melt"); }
  { Sim s; s.probe = false; s.skip_splash(); s.run(3000); shot("19-no-probe"); }
  // Menu
  { Sim s; s.temp = 40; s.skip_splash(); s.run(2000); s.tap(BTN_Y); s.run(300); shot("20-menu");
    s.tap(BTN_X); s.tap(BTN_A); s.tap(BTN_A); shot("21-menu-edit-melt");
    s.tap(BTN_Y); for (int i = 0; i < 5; ++i) s.tap(BTN_B); shot("22-menu-hob");
    s.tap(BTN_X); s.tap(BTN_A); shot("23-menu-hob-edit");
    s.tap(BTN_Y); s.tap(BTN_B); s.tap(BTN_B); s.link = LinkState::NotSetUp; s.run(300); shot("24-menu-wifi"); }
  return 0;
}
