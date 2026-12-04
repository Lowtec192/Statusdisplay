// Display.h - MAX7219-Kette als Pixelpuffer + Text/Icons
#pragma once
#include <Arduino.h>
#include <SPI.h>
#include "Fonts.h"

// Bild-Takt: gezeichnet wird nicht bei jedem Schleifendurchlauf, sondern nur, wenn sich das Bild
// aendern kann. Zeichenfunktionen mit Bewegung (Lauftext, Blinken) melden mit frameIn(), in wie vielen
// ms der naechste Schritt faellig ist; sonst spaetestens nach FRAME_MAX_MS (config.h). Siehe loop().
extern uint32_t g_frameNext;
inline void frameIn(uint32_t ms) {
  uint32_t t = millis() + ms;
  if ((int32_t)(t - g_frameNext) < 0) g_frameNext = t;
}

class Display {
public:
  static const int H = 8;
  int W;

  Display(uint8_t modules, uint8_t pinSck, uint8_t pinMosi, uint8_t pinCs,
          uint32_t spiHz, int rotate, bool mirror, bool reverse);
  explicit Display(uint8_t modules);   // virtuell (ohne SPI): Bild fuer ein Slave-Display im Verbund
  ~Display();
  // Hardware zur Laufzeit (Einstellungen -> Hardware): vor begin() aufrufen
  void configure(uint8_t modules, uint8_t pinSck, uint8_t pinMosi, uint8_t pinCs, int rotate, bool mirror, bool reverse);
  void orientation(int rotate, bool mirror, bool reverse);   // sofort wirksam (Ausrichtung testen)
  void testPattern();                // je Modul Punkt links oben + Nummer
  bool isVirtual() const { return virt; }
  int modules() const { return n; }
  void begin();
  void show();                       // sendet nur bei Aenderung
  void brightness(uint8_t v);        // 0..15 (Stufe aus Zeitplan/Hand; der Ausgleich kommt dazu)
  // Helligkeitsausgleich dieses Geraets (Einstellungen -> Hardware): -8..+8 Stufen auf jede Helligkeit,
  // damit Module mit anderer LED-Farbe (andere Lichtausbeute) gleich hell wirken. Sofort wirksam.
  void trim(int t);
  int trimValue() const { return trimV; }
  uint8_t hwBrightness() const;      // tatsaechlich gesendete Stufe 0..15
  void power(bool on);
  // fuer die Live-Vorschau: zuletzt gesendetes Bild (n*8 Byte, Zeile y / Modul m -> [y*n+m], MSB links)
  const uint8_t* frame() const { return last; }
  int frameBytes() const { return n * 8; }
  uint8_t curBrightness() const { return bright; }
  bool isOn() const { return on; }

  // Zeichnen
  void clear() { memset(buf, 0, n * 8); }
  void load(const uint8_t* src, int bytes) { memcpy(buf, src, bytes < n * 8 ? bytes : n * 8); }   // fertiges Bild
  // Text dauerhaft zeigen: steht mittig, wenn er passt, sonst endlos von rechts nach links.
  // el = ms seit Start, blink = 650 ms an / 350 ms aus
  void loopText(const char* s, int w, uint32_t el, bool blink, uint16_t msPerPx);
  void pixel(int x, int y, bool on = true);
  bool getPixel(int x, int y) const;
  void rect(int x, int y, int w, int h);
  void fillRect(int x, int y, int w, int h, bool on = true);
  void columns(const uint8_t* cols, int w, int x, int y = 0);   // Spaltenbytes, Bit0 oben

  // Text (UTF-8)
  int text(const char* s, int x, const Font& f = F5, int y = 0, int spacing = 1);
  int textWidth(const char* s, const Font& f = F5, int spacing = 1) const;
  int textRight(const char* s, int xr, const Font& f = F5, int y = 0);
  int textCenter(const char* s, int x0, int w, const Font& f = F5, int y = 0);

  // Icons (aus Icons.h), gibt Breite zurueck
  int icon(const char* name, int x, int y = 0);
  static int iconWidth(const char* name);

private:
  uint8_t n;
  bool virt = false;
  uint8_t pSck, pMosi, pCs;
  uint32_t hz;
  int rot;
  bool mir, rev;
  uint8_t* buf;          // n*8 Byte, Zeile y / Modul m -> buf[y*n+m], MSB = links
  uint8_t* last;
  uint8_t* tmp;          // gedrehte Bloecke fuer die Ausgabe
  bool forceSend = true;
  uint8_t bright = 2;
  int8_t trimV = 0;
  bool started = false;
  bool on = true;
  SPISettings spiSet;

  void sendAll(uint8_t reg, uint8_t val);
  void block(int m, uint8_t out[8]) const;
};

// UTF-8 -> Codepoint, setzt p weiter
uint16_t utf8Next(const char*& p);
const Glyph* findGlyph(const Font& f, uint16_t cp);
