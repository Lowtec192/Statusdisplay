// Verlauf (History): Minutenpunkte, 5-Minuten-Mittel, Luecken, JSON fuer die Diagramme
#include "../Statusdisplay/Statusdisplay.ino"
#include "../Statusdisplay/Web.cpp"
#include "Preferences.h"
#include <iostream>

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { fails++; std::cout << "FEHLER: " << msg << "\n"; } else std::cout << "ok: " << msg << "\n"; } while (0)
static std::string req(const char* path, HTTPMethod method, const std::string& body) {
  server.argv.clear(); server.authOk = true;
  if (body.size()) server.argv["plain"] = body;
  server.find(path, method)->fn();
  return server.body;
}

int main() {
  WiFiClient::inbox = std::string("\x20\x02\x00\x00", 4);
  g_nvs["net/ssid"] = "Lowies Bude";
  setup();
  for (int t = 0; t < 200; t += 5) { loop(); delay(3); }

  History h;
  for (int i = 0; i < 7; i++) h.addMinute({(uint8_t)(20 + i * 2), (int16_t)(450 + i), (int8_t)(-60 - i), (uint16_t)(200 - i)});
  h.addMinute({255, INT16_MIN, 0, 0});                       // Minute ohne Daten
  JsonDocument d; h.json(d.to<JsonObject>(), false, millis());
  std::string s; serializeJson(d, s); std::cout << s << "\n";
  CHECK(d["step"] == 60 && d["load"].size() == 8 && d["load"][0] == 10.0 && d["load"][6] == 16.0 && d["temp"][0] == 45.0f && d["rssi"][1] == -61,
        "2 h: Minutenpunkte, aeltester zuerst, Last in %");
  CHECK(d["load"][7].isNull() && d["temp"][7].isNull() && d["rssi"][7].isNull() && d["heap"][7].isNull(), "Minute ohne Daten bleibt Luecke");
  JsonDocument e; h.json(e.to<JsonObject>(), true, millis());
  CHECK(e["step"] == 300 && e["load"].size() == 1 && e["load"][0] == 12.0 && e["heap"][0] == 196 && e["rssi"][0] == -62,
        "24 h: Mittel aus 5 Minuten (Last/Signal), Speicher als Minimum");
  for (int i = 0; i < 130; i++) h.addMinute({10, 400, -50, 100});
  JsonDocument f; h.json(f.to<JsonObject>(), false, millis());
  CHECK(f["load"].size() == History::MIN_N, "Ring 2 h haelt 120 Punkte");

  // im Betrieb: nach einer Minute der erste Punkt, abrufbar per REST
  for (int t = 0; t < 62000; t += 50) { loop(); delay(50); }
  JsonDocument g; deserializeJson(g, req("/api/history", HTTP_GET, ""));
  std::string gs; serializeJson(g, gs); std::cout << gs << "\n";
  CHECK(g["load"].size() >= 1 && g["temp"][0] == 47.3f && g["heap"][0].as<int>() > 0, "GET /api/history: erster Minutenpunkt mit Temperatur und Speicher");
  server.argv["range"] = "day";
  server.find("/api/history", HTTP_GET)->fn();
  CHECK(server.body.find("\"step\":300") != std::string::npos, "?range=day liefert den 24-h-Verlauf");

  std::cout << (fails ? "FEHLER " : "ALLES OK ") << fails << "\n";
  return fails ? 1 : 0;
}
