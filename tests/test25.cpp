// Board-Profil XIAO ESP32-S3: dieselbe Firmware fuer den S3 gebaut (-DCONFIG_IDF_TARGET_ESP32S3)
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

  CHECK(std::string(BOARD_NAME) == "XIAO ESP32-S3" && BOARD_MCU == MCU_ESP32S3, "Profil nach Chip gewaehlt: XIAO ESP32-S3");
  CHECK(PIN_SCK == 7 && PIN_MOSI == 9 && PIN_CS == 4 && PIN_SDA == 5 && PIN_SCL == 6 && PIN_BOOT == 0,
        "Standard-Pins an denselben Beschriftungen wie beim C6 (D8/D10/D3/D4/D5), BOOT = GPIO 0");
  CHECK(boardPinName(7) == "D8 (GPIO 7)" && boardPinName(43) == "D6 (GPIO 43)" && !boardPinOk(19) && !boardPinOk(0),
        "Beschriftung S3: GPIO7 = D8, GPIO43 = D6; USB (19) und BOOT (0) nicht waehlbar");
  CHECK(boardUartPin(43) && boardUartPin(44) && !boardUartPin(16), "serielle Schnittstelle: D6/D7 = GPIO 43/44");
  CHECK(disp.trimValue() == 0, "Display laeuft");

  JsonDocument h; deserializeJson(h, req("/api/hw", HTTP_GET, ""));
  CHECK(h["board"] == "XIAO ESP32-S3" && h["pins"][8]["g"] == 7 && h["pins"][8]["l"] == "D8" && h["sck"] == 7,
        "GET /api/hw: Board und Pin-Liste des S3");
  std::string r = req("/api/hw", HTTP_POST, R"({"action":"save","sck":19,"restart":false})");
  CHECK(r.find("\"ok\":false") != std::string::npos && r.find("XIAO ESP32-S3") != std::string::npos, "GPIO 19 (USB) beim S3 abgelehnt");

  JsonDocument s; deserializeJson(s, req("/api/settings", HTTP_GET, ""));
  CHECK(s["cfg"]["ant_select"] == false, "keine Antennenwahl (nur U.FL) -> Web-UI blendet sie aus");

  CHECK(verbund.myMcu == MCU_ESP32S3, "meldet im Verbund ESP32-S3");

  std::cout << (fails ? "FEHLER " : "ALLES OK ") << fails << "\n";
  return fails ? 1 : 0;
}
