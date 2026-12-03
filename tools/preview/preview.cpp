// PC preview: runs the real app and screen code with simulated temperatures
// and buttons, and writes PNG screenshots. Build with build.sh.
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "libraries/pico_graphics/pico_graphics.hpp"
#include "app.hpp"
#include "config.hpp"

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
  App app{Settings{62.0f}, 0};
  ButtonGestures gestures;
  uint32_t now = 0, next_reading = 800;
  float temp = 20; float rate_per_s = 0; bool probe = true;
  void run(uint32_t ms, uint8_t buttons = 0) {
    for (uint32_t t = 0; t < ms; t += cfg::FRAME_MS) {
      now += cfg::FRAME_MS; temp += rate_per_s * cfg::FRAME_MS / 1000.0f;
      bool nr = false; if (probe && now >= next_reading) { nr = true; next_reading = now + 800; }
      ButtonEvents ev = gestures.update(buttons, now);
      app.update(now, ev, probe, temp, nr);
    }
    app.draw(g);
  }
};

int main(int argc, char **argv) {
  crc_init(); outdir = argc > 1 ? argv[1] : ".";
  { Sim s; s.temp = 24; s.rate_per_s = 0.05f;
    s.run(300); shot("01-splash-logo-in"); s.run(900); shot("02-splash-logo"); s.run(1100); shot("03-splash-candle-lighting"); s.run(900); shot("04-splash-candle"); s.run(1100); shot("04b-splash-title"); s.run(800); shot("04c-splash-fade");
    s.run(3000); shot("05-main-cold-warming");
    s.run(100, 1 << BTN_A); s.run(100); s.run(40000); shot("06-main-timer-running"); }
  for (float t : {35.0f, 45.0f, 52.0f, 57.0f, 60.0f}) { Sim s; s.temp = t; s.rate_per_s = 0.03f; s.run(9000); char n[40]; snprintf(n, 40, "07-main-%02.0fC-warming", t); shot(n); }
  { Sim s; s.temp = 61.3f; s.rate_per_s = 0.01f; s.run(4000); s.run(200); shot("08-alarm-flash-a"); s.run(400); shot("09-alarm-flash-b");
    s.run(100, 1 << BTN_Y); s.run(100); s.rate_per_s = 0; s.run(4000); shot("10-at-temp-silenced"); }
  for (float t : {66.0f, 72.0f, 80.0f}) { Sim s; s.temp = t; s.rate_per_s = -0.04f; s.run(9000); char n[40]; snprintf(n, 40, "11-main-%02.0fC-cooling", t); shot(n); }
  { Sim s; s.probe = false; s.run(6000); shot("12-no-probe"); }
  { Sim s; s.temp = 40; s.run(4000); s.run(3200, (1 << BTN_X) | (1 << BTN_Y)); s.run(100); s.run(100, 1 << BTN_B); s.run(100); s.run(100, 1 << BTN_B); s.run(100); shot("13-setpoint-mode"); }
  return 0;
}
