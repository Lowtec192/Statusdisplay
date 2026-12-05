// Hardware.cpp
#include "Hardware.h"
#include "config.h"
#include <Preferences.h>

Hardware hw;

Hardware::Hardware() { reset(); }

void Hardware::reset() {
  modules = MODULES;
  rotate = ROTATE;
  mirror = MIRROR;
  reverse = REVERSE;
  sck = PIN_SCK;
  mosi = PIN_MOSI;
  cs = PIN_CS;
  sda = PIN_SDA;
  scl = PIN_SCL;
  buzzer = PIN_BUZZER;
  volume = BUZZER_VOL;
  buzType = 0;
  led = LED_COLOR;
  trim = 0;
}

void Hardware::load() {
  Preferences p;
  if (!p.begin("hw", true)) return;
  modules = constrain((int)p.getUChar("mods", MODULES), 1, 24);
  rotate = p.getUShort("rot", ROTATE);
  mirror = p.getUChar("mir", MIRROR);
  reverse = p.getUChar("rev", REVERSE);
  sck = p.getUChar("sck", PIN_SCK);
  mosi = p.getUChar("mosi", PIN_MOSI);
  cs = p.getUChar("cs", PIN_CS);
  sda = p.getUChar("sda", PIN_SDA);
  scl = p.getUChar("scl", PIN_SCL);
  uint8_t b = p.getUChar("buz", PIN_BUZZER < 0 ? 255 : PIN_BUZZER);
  buzzer = b == 255 ? -1 : b;
  volume = constrain((int)p.getUChar("vol", BUZZER_VOL), 1, 3);
  buzType = p.getUChar("buzt", 0) > 2 ? 0 : p.getUChar("buzt", 0);
  led = ledColor(p.getUChar("led", LED_COLOR));
  trim = constrain((int)p.getChar("btrim", 0), -8, 8);
  p.end();
}

void Hardware::save() {
  Preferences p;
  p.begin("hw", false);
  p.putUChar("mods", modules);
  p.putUShort("rot", rotate);
  p.putUChar("mir", mirror);
  p.putUChar("rev", reverse);
  p.putUChar("sck", sck);
  p.putUChar("mosi", mosi);
  p.putUChar("cs", cs);
  p.putUChar("sda", sda);
  p.putUChar("scl", scl);
  p.putUChar("buz", buzzer < 0 ? 255 : buzzer);
  p.putUChar("vol", volume);
  p.putUChar("buzt", buzType);
  p.putUChar("led", led);
  p.putChar("btrim", trim);
  p.end();
}

void Hardware::toJson(JsonObject o) const {
  o["modules"] = modules;
  o["rotate"] = rotate;
  o["mirror"] = mirror;
  o["reverse"] = reverse;
  o["sck"] = sck;
  o["mosi"] = mosi;
  o["cs"] = cs;
  o["sda"] = sda;
  o["scl"] = scl;
  o["buzzer"] = buzzer;
#if defined(ARDUINO_USB_CDC_ON_BOOT) && !ARDUINO_USB_CDC_ON_BOOT && defined(BOARD_UART_TX)
  o["uart_pins"] = true;                         // UART0-Pins belegt die serielle Schnittstelle
  JsonArray u = o["uart"].to<JsonArray>();
  u.add(BOARD_UART_TX);
  u.add(BOARD_UART_RX);
#endif
  // Board-Profil fuer die Web-UI: Name und waehlbare Pins mit Beschriftung
  o["board"] = BOARD_NAME;
  JsonArray bp = o["pins"].to<JsonArray>();
  for (size_t i = 0; i < BOARD_PIN_COUNT; i++) {
    JsonObject e = bp.add<JsonObject>();
    e["g"] = BOARD_PINS[i].gpio;
    e["l"] = BOARD_PINS[i].label;
  }
  o["volume"] = volume;
  static const char* BT[] = {"passive", "active_high", "active_low"};
  o["buzzer_type"] = BT[buzType <= 2 ? buzType : 0];
  o["led"] = String(led);
  o["trim"] = trim;
  JsonObject d = o["defaults"].to<JsonObject>();
  d["modules"] = MODULES;
  d["rotate"] = ROTATE;
  d["mirror"] = MIRROR;
  d["reverse"] = REVERSE;
  d["sck"] = PIN_SCK;
  d["mosi"] = PIN_MOSI;
  d["cs"] = PIN_CS;
  d["sda"] = PIN_SDA;
  d["scl"] = PIN_SCL;
  d["buzzer"] = PIN_BUZZER;
  d["led"] = String(LED_COLOR);
  d["trim"] = 0;
}

// Welche Pins gehen, steht im Board-Profil (Board.h)
static String pinErr(const char* what, int gpio) {
  return String(what) + ": GPIO " + gpio + " liegt beim " BOARD_NAME " nicht an der Stiftleiste (frei: " + boardPinRange() + ")";
}

const char* (*hwExtraPinUser)(int gpio) = nullptr;

const char* hwPinUser(int g) {
  if (g < 0) return nullptr;
  if (g == hw.sck) return "MAX7219 CLK";
  if (g == hw.mosi) return "MAX7219 DIN";
  if (g == hw.cs) return "MAX7219 CS";
  if (g == hw.sda) return "Sensor SDA";
  if (g == hw.scl) return "Sensor SCL";
  if (g == hw.buzzer) return "Summer";
  return nullptr;
}

String Hardware::fromJson(JsonVariantConst d, bool& needRestart) {
  Hardware n = *this;
  if (!d["modules"].isNull()) n.modules = d["modules"].as<int>();
  if (!d["rotate"].isNull()) n.rotate = d["rotate"].as<int>();
  if (!d["mirror"].isNull()) n.mirror = d["mirror"].as<bool>();
  if (!d["reverse"].isNull()) n.reverse = d["reverse"].as<bool>();
  const char* keys[] = {"sck", "mosi", "cs", "sda", "scl"};
  uint8_t* vals[] = {&n.sck, &n.mosi, &n.cs, &n.sda, &n.scl};
  for (int i = 0; i < 5; i++) {
    if (d[keys[i]].isNull()) continue;
    int v = d[keys[i]].as<int>();
    if (!boardPinOk(v)) return pinErr((String("Pin ") + keys[i]).c_str(), v);
    *vals[i] = v;
  }
  if (!d["buzzer"].isNull()) {
    int b = d["buzzer"].as<int>();
    if (b >= 0 && !boardPinOk(b)) return pinErr("Summer", b);
    n.buzzer = b < 0 ? -1 : b;
  }
  if (!d["buzzer_type"].isNull()) {               // "passive" / "active_high" / "active_low" (oder 0..2)
    String t = d["buzzer_type"].as<String>();
    if (t == "passive" || t == "0") n.buzType = 0;
    else if (t == "active_high" || t == "active" || t == "1") n.buzType = 1;
    else if (t == "active_low" || t == "2") n.buzType = 2;
    else return "Summer-Typ: passive / active_high / active_low";
  }
  if (!d["volume"].isNull()) {
    int v = d["volume"].as<int>();
    if (v < 1 || v > 3) return "Lautstaerke: 1..3";
    n.volume = v;
  }
  if (!d["led"].isNull()) {
    String c = d["led"].as<String>();
    if (c.length() != 1 || ledColor(c[0]) != c[0]) return "LED-Farbe: r / g / b / y / w";
    n.led = c[0];
  }
  if (!d["trim"].isNull()) {
    int t = d["trim"].as<int>();
    if (t < -8 || t > 8) return "Helligkeitsausgleich: -8..+8";
    n.trim = t;
  }
  for (int i = 0; i < 5 && n.buzzer >= 0; i++)
    if (*vals[i] == n.buzzer) return "Pin doppelt belegt: " + boardPinName(n.buzzer);
  int dm = d["modules"].isNull() ? n.modules : d["modules"].as<int>();
  if (dm < 1 || dm > 24) return "Module: 1..24";
  if (n.rotate != 0 && n.rotate != 90 && n.rotate != 180 && n.rotate != 270) return "Drehung: 0 / 90 / 180 / 270";
  for (int i = 0; i < 5; i++)
    for (int j = i + 1; j < 5; j++)
      if (*vals[i] == *vals[j]) return "Pin doppelt belegt: " + boardPinName(*vals[i]);
  for (int i = 0; i < 6 && hwExtraPinUser; i++) {
    int v = i < 5 ? *vals[i] : n.buzzer;
    const char* u = v >= 0 ? hwExtraPinUser(v) : nullptr;
    if (u) return boardPinName(v) + " ist schon belegt (" + u + ")";
  }
#if defined(ARDUINO_USB_CDC_ON_BOOT) && !ARDUINO_USB_CDC_ON_BOOT
  // Ohne "USB CDC On Boot" laeuft Serial ueber UART0 = GPIO16 (TX) / GPIO17 (RX) - dort stoert jeder Log-Text
  for (int i = 0; i < 6; i++) {
    int v = i < 5 ? *vals[i] : n.buzzer;
    if (boardUartPin(v))
      return boardPinName(v) + " ist gerade die serielle Schnittstelle - in der Arduino IDE unter Werkzeuge "
             "'USB CDC On Boot: Enabled' einstellen und neu flashen, oder einen anderen Pin nehmen";
  }
#endif
  // Der Summer wechselt ohne Neustart (WebUi::handleHw haengt ihn um)
  needRestart = n.modules != modules || n.sck != sck || n.mosi != mosi || n.cs != cs || n.sda != sda || n.scl != scl;
  *this = n;
  save();
  return "";
}
