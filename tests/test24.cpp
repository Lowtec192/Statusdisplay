// Board-Profil (Board.h): Pin-Liste mit Beschriftung fuer die Web-UI, Pruefung gegen die Stiftleiste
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
static void run(int ms) { for (int t = 0; t < ms; t += 5) { loop(); delay(3); } }

int main() {
  WiFiClient::inbox = std::string("\x20\x02\x00\x00", 4);
  g_nvs["net/ssid"] = "Lowies Bude";
  setup();
  run(200);

  // Standardbelegung kommt aus dem Board-Profil und ist unveraendert
  CHECK(PIN_SCK == 19 && PIN_MOSI == 18 && PIN_CS == 21 && PIN_SDA == 22 && PIN_SCL == 23 && PIN_BOOT == 9,
        "Standard-Pins wie bisher (D8/D10/D3/D4/D5, BOOT 9)");
  CHECK(BOARD_PIN_COUNT == 11, "XIAO: 11 Pins an der Stiftleiste");
  CHECK(std::string(boardPinLabel(19)) == "D8" && boardPinName(18) == "D10 (GPIO 18)" && boardPinName(5) == "GPIO 5",
        "Beschriftung: GPIO19 = D8, GPIO18 = D10, unbekannt = GPIO-Nummer");
  CHECK(!boardPinOk(3) && !boardPinOk(14) && !boardPinOk(12) && !boardPinOk(9) && boardPinOk(0) && boardPinOk(20),
        "Antenne (3/14), USB (12) und BOOT (9) nicht waehlbar, D0/D9 schon");

  JsonDocument h; deserializeJson(h, req("/api/hw", HTTP_GET, ""));
  CHECK(h["board"] == "XIAO ESP32-C6", "GET /api/hw nennt das Board");
  JsonArrayConst ps = h["pins"].as<JsonArrayConst>();
  CHECK(ps.size() == 11 && ps[0]["g"] == 0 && ps[0]["l"] == "D0" && ps[8]["g"] == 19 && ps[8]["l"] == "D8" && ps[10]["l"] == "D10",
        "Pin-Liste mit GPIO und Beschriftung, Reihenfolge D0..D10");
  CHECK(h["sck"] == 19 && h["defaults"]["sck"] == 19, "gespeichert wird weiter die GPIO-Nummer");

  std::string r = req("/api/hw", HTTP_POST, R"({"action":"save","sck":3,"restart":false})");
  std::cout << r << "\n";
  CHECK(r.find("\"ok\":false") != std::string::npos && r.find("XIAO ESP32-C6") != std::string::npos && r.find("D0..D10") != std::string::npos,
        "GPIO 3 (Antennenschalter) abgelehnt, Meldung nennt Board und D0..D10");
  r = req("/api/hw", HTTP_POST, R"({"action":"save","buzzer":14,"restart":false})");
  CHECK(r.find("\"ok\":false") != std::string::npos && r.find("Summer") != std::string::npos, "Summer an GPIO 14 abgelehnt");
  r = req("/api/hw", HTTP_POST, R"({"action":"save","cs":19,"restart":false})");
  std::cout << r << "\n";
  CHECK(r.find("D8 (GPIO 19)") != std::string::npos && r.find("doppelt") != std::string::npos, "Doppelbelegung nennt D8 (GPIO 19)");
  r = req("/api/hw", HTTP_POST, R"({"action":"save","buzzer":2,"restart":false})");
  CHECK(r.find("\"ok\":true") != std::string::npos && g_nvs["hw/buz"] == "2", "Summer an D2 gespeichert");

  JsonDocument st; deserializeJson(st, req("/api/settings", HTTP_GET, ""));
  CHECK(st["cfg"]["ant_select"] == true, "C6: Antennenwahl intern/extern bleibt");
  CHECK(std::string(BOARD_NAME) == "XIAO ESP32-C6" && verbund.myMcu == MCU_ESP32C6, "Profil nach Chip gewaehlt: XIAO ESP32-C6, meldet ESP32-C6");
  // Bild-Takt: ohne Bewegung ~25 Bilder/s (FRAME_MAX_MS 40), mit Lauftext ein Bild je Pixelschritt (30 ms)
  for (int t = 0; t < 4200; t += 2) { loop(); delay(2); }
  float idleFps = g_fps;
  req("/api/text", HTTP_POST, R"({"text":"Ein langer Lauftext, der ueber das ganze Display scrollt und den Takt bestimmt","prio":true})");
  for (int t = 0; t < 4200; t += 2) { loop(); delay(2); }
  std::cout << "Bilder/s ohne Bewegung " << idleFps << ", mit Lauftext " << g_fps << ", Last " << g_loopLoad << " %\n";
  CHECK(idleFps > 15 && idleFps < 30, "ohne Bewegung: hoechstens alle 40 ms gezeichnet (statt bei jedem Durchlauf)");
  CHECK(g_fps > 25 && g_fps < 40, "mit Lauftext: ein Bild je Pixelschritt (~33/s)");
  CHECK(!server.delayOn, "Webserver wartet nicht in handleClient() (sonst zaehlt 1 ms je Durchlauf als Last)");
  std::cout << (fails ? "FEHLER " : "ALLES OK ") << fails << "\n";
  return fails ? 1 : 0;
}
