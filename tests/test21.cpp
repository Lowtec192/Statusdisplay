// Helligkeitsausgleich (Einstellungen -> Hardware): Stufe + Ausgleich, live, gespeichert, Grenzen
#include "../Statusdisplay/Statusdisplay.ino"
#include "../Statusdisplay/Web.cpp"
#include "Preferences.h"
#include <iostream>

extern int g_int;
static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { fails++; std::cout << "FEHLER: " << msg << "\n"; } else std::cout << "ok: " << msg << "\n"; } while (0)

static std::string req(const char* path, HTTPMethod method, const std::string& body) {
  server.argv.clear(); server.authOk = true;
  if (body.size()) server.argv["plain"] = body;
  server.find(path, method)->fn();
  return server.body;
}
static void run(int ms) { for (int t = 0; t < ms; t += 5) { loop(); delay(3); } }

int main() {
  WiFiClient::inbox = std::string("\x20\x02\x00\x00", 4);
  g_nvs["net/ssid"] = "Lowies Bude";
  g_nvs["hw/btrim"] = "-2";                          // gespeichert: zwei Stufen dunkler
  setup();
  run(300);
  CHECK(disp.trimValue() == -2, "Ausgleich beim Start aus dem Flash geladen");
  req("/api/cmd", HTTP_POST, R"({"brightness":6})");
  run(200);
  CHECK(disp.curBrightness() == 6 && g_int == 4, "Stufe 6 mit Ausgleich -2 -> MAX7219 bekommt 4");
  JsonDocument st; deserializeJson(st, req("/api/state", HTTP_GET, ""));
  CHECK(st["app"]["brightness"] == 6, "Zustand/Anzeige nennt weiter die Stufe ohne Ausgleich");
  JsonDocument h; deserializeJson(h, req("/api/hw", HTTP_GET, ""));
  CHECK(h["trim"] == -2 && h["bright_now"] == 6 && h["defaults"]["trim"] == 0, "GET /api/hw: trim, bright_now, Werkseinstellung 0");

  // Schieberegler: nur anzeigen
  std::string r = req("/api/hw", HTTP_POST, R"({"action":"trim","trim":3})");
  std::cout << r << "\n";
  CHECK(g_int == 9 && r.find("\"bright_hw\":9") != std::string::npos, "Vorschau +3 wirkt sofort (6+3=9)");
  CHECK(g_nvs["hw/btrim"] == "-2", "Vorschau speichert nichts");
  // Loslassen -> automatisch speichern (wie die Web-UI: alle Felder, restart:false)
  JsonDocument b; deserializeJson(b, req("/api/hw", HTTP_GET, ""));
  b["trim"] = 3; b["action"] = "save"; b["restart"] = false;
  std::string body; serializeJson(b, body);
  r = req("/api/hw", HTTP_POST, body);
  std::cout << r << "\n";
  CHECK(g_nvs["hw/btrim"] == "3" && g_int == 9 && r.find("\"restart\":false") != std::string::npos, "gespeichert, ohne Neustart");
  // Grenzen
  req("/api/cmd", HTTP_POST, R"({"brightness":14})");
  run(200);
  CHECK(g_int == 15, "14+3 wird auf 15 begrenzt");
  req("/api/hw", HTTP_POST, R"({"action":"trim","trim":-8})");
  req("/api/cmd", HTTP_POST, R"({"brightness":2})");
  run(200);
  CHECK(g_int == 0, "2-8 wird auf 0 begrenzt");
  r = req("/api/hw", HTTP_POST, R"({"action":"save","trim":9,"restart":false})");
  CHECK(r.find("\"ok\":false") != std::string::npos && g_nvs["hw/btrim"] == "3", "Ausgleich 9 abgelehnt");
  req("/api/hw", HTTP_POST, R"({"action":"trim","trim":99})");
  CHECK(disp.trimValue() == 8, "Vorschau begrenzt auf +8");
  // Automatik (Zeitplan) bekommt den Ausgleich ebenso
  req("/api/hw", HTTP_POST, R"({"action":"save","trim":-1,"restart":false})");
  req("/api/cmd", HTTP_POST, R"({"brightness":-1})");
  run(300);
  CHECK(g_int == std::max(0, (int)disp.curBrightness() - 1), "Helligkeit nach Zeitplan + Ausgleich -1");

  // Slave-Weg: ein zweites echtes Display (wie Link::applyPower) - Ausgleich vor begin() gesetzt
  Display x(4, 19, 18, 20, 1000000, 0, false, false);
  x.trim(2);
  x.begin();
  CHECK(g_int == 4, "begin() sendet schon Grundstufe 2 + Ausgleich 2");
  x.brightness(5);
  CHECK(g_int == 7 && x.hwBrightness() == 7 && x.curBrightness() == 5, "Slave: 5 + 2 = 7");
  Display v(4);                                       // virtuelles Bild fuer die Vorschau
  v.trim(-3); v.brightness(5);
  CHECK(v.curBrightness() == 5 && g_int == 7, "virtuelles Display sendet nichts");

  std::cout << (fails ? "FEHLER " : "ALLES OK ") << fails << "\n";
  return fails ? 1 : 0;
}
