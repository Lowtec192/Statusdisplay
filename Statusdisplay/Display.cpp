// Display.cpp
#include "Display.h"
#include "Icons.h"

uint32_t g_frameNext = 0;

static const uint8_t REG_DIGIT0 = 0x01, REG_DECODE = 0x09, REG_INTENSITY = 0x0A,
                     REG_SCANLIMIT = 0x0B, REG_SHUTDOWN = 0x0C, REG_TEST = 0x0F;

static inline uint8_t rev8(uint8_t v) {
  v = (v & 0xF0) >> 4 | (v & 0x0F) << 4;
  v = (v & 0xCC) >> 2 | (v & 0x33) << 2;
  v = (v & 0xAA) >> 1 | (v & 0x55) << 1;
  return v;
}

Display::Display(uint8_t modules, uint8_t pinSck, uint8_t pinMosi, uint8_t pinCs,
                 uint32_t spiHz, int rotate, bool mirror, bool reverse)
  : W(modules * 8), n(modules), pSck(pinSck), pMosi(pinMosi), pCs(pinCs), hz(spiHz),
    rot(((rotate % 360) + 360) % 360), mir(mirror), rev(reverse),
    spiSet(spiHz, MSBFIRST, SPI_MODE0) {
  buf = new uint8_t[n * 8]();
  last = new uint8_t[n * 8]();
  tmp = new uint8_t[n * 8]();
}

Display::Display(uint8_t modules)
  : W(modules * 8), n(modules), virt(true), pSck(0), pMosi(0), pCs(0), hz(0),
    rot(0), mir(false), rev(false), spiSet(1000000, MSBFIRST, SPI_MODE0) {
  buf = new uint8_t[n * 8]();
  last = new uint8_t[n * 8]();
  tmp = new uint8_t[n * 8]();
}

Display::~Display() { delete[] buf; delete[] last; delete[] tmp; }

void Display::configure(uint8_t modules, uint8_t pinSck, uint8_t pinMosi, uint8_t pinCs, int rotate, bool mirror, bool reverse) {
  if (modules < 1) modules = 1;
  if (modules != n) {
    delete[] buf; delete[] last; delete[] tmp;
    n = modules;
    W = n * 8;
    buf = new uint8_t[n * 8]();
    last = new uint8_t[n * 8]();
    tmp = new uint8_t[n * 8]();
  }
  pSck = pinSck;
  pMosi = pinMosi;
  pCs = pinCs;
  orientation(rotate, mirror, reverse);
}

void Display::orientation(int rotate, bool mirror, bool reverse) {
  rot = ((rotate % 360) + 360) % 360;
  mir = mirror;
  rev = reverse;
  forceSend = true;
}

void Display::testPattern() {
  clear();
  for (int m = 0; m < n; m++) {
    char s[4];
    snprintf(s, sizeof s, "%d", m + 1);
    pixel(m * 8, 0);
    textCenter(s, m * 8, 8, F3, 1);
  }
}

void Display::begin() {
  if (virt) return;
  pinMode(pCs, OUTPUT);
  digitalWrite(pCs, HIGH);
  SPI.begin(pSck, -1, pMosi, -1);
  sendAll(REG_SHUTDOWN, 0);
  sendAll(REG_TEST, 0);
  sendAll(REG_DECODE, 0);
  sendAll(REG_SCANLIMIT, 7);
  sendAll(REG_INTENSITY, hwBrightness());
  for (uint8_t r = 0; r < 8; r++) sendAll(REG_DIGIT0 + r, 0);
  sendAll(REG_SHUTDOWN, 1);
  forceSend = true;
  started = true;
}

void Display::sendAll(uint8_t reg, uint8_t val) {
  if (virt) return;
  SPI.beginTransaction(spiSet);
  digitalWrite(pCs, LOW);
  for (uint8_t m = 0; m < n; m++) { SPI.transfer(reg); SPI.transfer(val); }
  digitalWrite(pCs, HIGH);
  SPI.endTransaction();
}

void Display::brightness(uint8_t v) {
  bright = v > 15 ? 15 : v;
  sendAll(REG_INTENSITY, hwBrightness());
}

uint8_t Display::hwBrightness() const {
  int b = (int)bright + trimV;
  return b < 0 ? 0 : b > 15 ? 15 : b;
}

void Display::trim(int t) {
  t = t < -8 ? -8 : t > 8 ? 8 : t;
  if (t == trimV) return;
  trimV = t;
  if (started) sendAll(REG_INTENSITY, hwBrightness());   // vor begin() ist SPI noch nicht bereit
}

void Display::power(bool p) {
  on = p;
  sendAll(REG_SHUTDOWN, p ? 1 : 0);
}

// 8 Zeilenbytes von Modul m (von links gezaehlt), gedreht/gespiegelt
void Display::block(int m, uint8_t b[8]) const {
  for (int y = 0; y < 8; y++) b[y] = buf[y * n + m];
  if (rot == 90 || rot == 270) {
    uint8_t t[8] = {0};
    for (int y = 0; y < 8; y++)
      for (int x = 0; x < 8; x++)
        if (b[y] & (0x80 >> x)) t[x] |= 0x80 >> y;
    for (int y = 0; y < 8; y++) b[y] = (rot == 90) ? t[7 - y] : rev8(t[y]);
  } else if (rot == 180) {
    for (int y = 0; y < 4; y++) {
      uint8_t a = b[y];
      b[y] = rev8(b[7 - y]);
      b[7 - y] = rev8(a);
    }
  }
  if (mir) for (int y = 0; y < 8; y++) b[y] = rev8(b[y]);
}

void Display::show() {
  if (!forceSend && memcmp(buf, last, n * 8) == 0) return;
  forceSend = false;
  memcpy(last, buf, n * 8);
  if (virt) return;
  for (int m = 0; m < n; m++) block(m, tmp + m * 8);
  for (uint8_t y = 0; y < 8; y++) {
    SPI.beginTransaction(spiSet);
    digitalWrite(pCs, LOW);
    for (int i = 0; i < n; i++) {
      int m = rev ? (n - 1 - i) : i;
      SPI.transfer(REG_DIGIT0 + y);
      SPI.transfer(tmp[m * 8 + y]);
    }
    digitalWrite(pCs, HIGH);
    SPI.endTransaction();
  }
}

// ------------------------------------------------------------- Zeichnen
void Display::loopText(const char* s, int w, uint32_t el, bool blink, uint16_t msPerPx) {
  clear();
  if (blink) {
    uint32_t ph = el % 1000;
    frameIn(ph < 650 ? 650 - ph : 1000 - ph);               // naechster Wechsel an/aus
    if (ph >= 650) return;
  }
  if (w <= W) {
    text(s, (W - w) / 2);
    return;
  }
  uint32_t mp = msPerPx ? msPerPx : 1;
  frameIn(mp - el % mp);                                     // naechster Pixelschritt
  uint32_t span = W + w;
  text(s, W - (int)((el / mp) % span));
}

void Display::pixel(int x, int y, bool on) {
  if (x < 0 || y < 0 || x >= W || y >= H) return;
  uint8_t& b = buf[y * n + (x >> 3)];
  uint8_t mask = 0x80 >> (x & 7);
  if (on) b |= mask; else b &= ~mask;
}

bool Display::getPixel(int x, int y) const {
  if (x < 0 || y < 0 || x >= W || y >= H) return false;
  return buf[y * n + (x >> 3)] & (0x80 >> (x & 7));
}

void Display::rect(int x, int y, int w, int h) {
  for (int i = 0; i < w; i++) { pixel(x + i, y); pixel(x + i, y + h - 1); }
  for (int j = 0; j < h; j++) { pixel(x, y + j); pixel(x + w - 1, y + j); }
}

void Display::fillRect(int x, int y, int w, int h, bool on) {
  for (int j = 0; j < h; j++)
    for (int i = 0; i < w; i++) pixel(x + i, y + j, on);
}

void Display::columns(const uint8_t* cols, int w, int x, int y) {
  for (int i = 0; i < w; i++) {
    int xx = x + i;
    if (xx < 0) continue;
    if (xx >= W) break;
    uint8_t c = cols[i];
    for (int b = 0; b < 8; b++)
      if (c & (1 << b)) pixel(xx, y + b);
  }
}

// ------------------------------------------------------------- Text
uint16_t utf8Next(const char*& p) {
  uint8_t c = (uint8_t)*p++;
  if (c < 0x80) return c;
  if ((c & 0xE0) == 0xC0 && (*p & 0xC0) == 0x80) {
    uint16_t cp = ((c & 0x1F) << 6) | (*p++ & 0x3F);
    return cp;
  }
  if ((c & 0xF0) == 0xE0 && (p[0] & 0xC0) == 0x80 && (p[1] & 0xC0) == 0x80) {
    uint16_t cp = ((c & 0x0F) << 12) | ((p[0] & 0x3F) << 6) | (p[1] & 0x3F);
    p += 2;
    return cp;
  }
  // 4-Byte-Sequenzen (Emoji) ueberspringen
  if ((c & 0xF8) == 0xF0) {
    for (int i = 0; i < 3 && (*p & 0xC0) == 0x80; i++) p++;
  }
  return '?';
}

const Glyph* findGlyph(const Font& f, uint16_t cp) {
  int lo = 0, hi = f.count - 1;            // Tabelle ist nach cp sortiert
  while (lo <= hi) {
    int mid = (lo + hi) / 2;
    if (f.glyphs[mid].cp == cp) return &f.glyphs[mid];
    if (f.glyphs[mid].cp < cp) lo = mid + 1; else hi = mid - 1;
  }
  return nullptr;
}

static const Glyph* glyphOrQ(const Font& f, uint16_t cp) {
  const Glyph* g = findGlyph(f, cp);
  return g ? g : findGlyph(f, '?');
}

int Display::text(const char* s, int x, const Font& f, int y, int spacing) {
  const char* p = s;
  while (*p) {
    const Glyph* g = glyphOrQ(f, utf8Next(p));
    if (x >= W) break;
    if (x + g->w > 0) columns(f.data + g->off, g->w, x, y);
    x += g->w + spacing;
  }
  return x;
}

int Display::textWidth(const char* s, const Font& f, int spacing) const {
  int w = 0;
  const char* p = s;
  while (*p) w += glyphOrQ(f, utf8Next(p))->w + spacing;
  return w ? w - spacing : 0;
}

int Display::textRight(const char* s, int xr, const Font& f, int y) {
  return text(s, xr - textWidth(s, f) + 1, f, y);
}

int Display::textCenter(const char* s, int x0, int w, const Font& f, int y) {
  return text(s, x0 + (w - textWidth(s, f)) / 2, f, y);
}

// ------------------------------------------------------------- Icons
static bool iconBits(const char* name, uint8_t r[8]) {
  return icons::get(name, r) || icons::get("unknown", r);
}

int Display::iconWidth(const char* name) {
  uint8_t r[8];
  return iconBits(name, r) ? icons::width(r) : 0;
}

int Display::icon(const char* name, int x, int y) {
  uint8_t r[8];
  if (!iconBits(name, r)) return 0;
  for (int yy = 0; yy < 8; yy++)
    for (int xx = 0; xx < 8; xx++)
      if (r[yy] & (0x80 >> xx)) pixel(x + xx, y + yy);
  return icons::width(r);
}
