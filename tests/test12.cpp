#include "../Statusdisplay/Statusdisplay.ino"
#include "../Statusdisplay/Web.cpp"
#include "HTTPClient.h"
#include "Preferences.h"
#include <iostream>
std::string screenAscii();
static void step(int ms) { for (int i = 0; i < ms / 5; i++) { loop(); delay(3); } }
static std::string post(const char* path, const std::string& body, bool basic) {
  server.argv.clear(); server.reqHdrs.clear(); server.authOk = basic; server.code = 0; server.body.clear();
  server.argv["plain"] = body; server.curUri = path; server.curMethod = HTTP_POST;
  auto* r = server.find(path, HTTP_POST); if (r) r->fn(); else server.nf();
  std::cout << "POST " << path << " -> " << server.code << " " << server.body << "\n"; return server.body;
}
static const char* AIRROHR = R"({"esp8266id": "13875803", "software_version": "NRZ-2024-136-B2/DE", "sensordatavalues":[
 {"value_type":"SDS_P1","value":"12.73"},{"value_type":"SDS_P2","value":"7.10"},
 {"value_type":"BME280_temperature","value":"8.42"},{"value_type":"BME280_pressure","value":"101325.00"},{"value_type":"BME280_humidity","value":"81.30"},
 {"value_type":"samples","value":"3925418"},{"value_type":"min_micro","value":"28"},{"value_type":"max_micro","value":"20146"},
 {"value_type":"interval","value":"145000"},{"value_type":"signal","value":"-67"}]})";
int main() {
  WiFiClient::inbox = std::string("\x20\x02\x00\x00", 4); g_nvs["net/ssid"] = "Lowies Bude";
  setup(); step(300);
  app.onMessage("cmd/services", R"([{"key":"pm25","icon":"drop","type":"text","src":"SDS_P2","timeout":600},
    {"key":"pm10","icon":"drop","type":"bar","max":50,"src":"SDS_P1","timeout":600},
    {"key":"aussen","icon":"thermo","type":"text","src":"BME280_temperature","timeout":600},
    {"key":"druck","icon":"home","type":"text","src":"BME280_pressure","timeout":600}])");
  post("/api/airrohr", AIRROHR, false);                 // ohne Login -> 401
  post("/api/airrohr", AIRROHR, true);
  post("/api/airrohr", "{\"foo\":1}", true);
  post("/api/airrohr", "kaputt", true);
  server.argv.clear(); server.find("/api/sensor", HTTP_GET)->fn(); std::cout << "GET /api/sensor -> " << server.body.substr(0, 330) << "...\n";
  server.argv.clear(); server.find("/api/svc", HTTP_GET)->fn(); std::cout << "GET /api/svc -> " << server.body << "\n";
  app.onMessage("cmd/mode", "overview"); step(400); std::cout << screenAscii();
  std::cout << "NVS Dienste: " << g_nvs["svc/list"].substr(0, 160) << "...\n";
  // Timeout: 11 min ohne neue Daten -> veraltet
  step(5000); delay(660000); step(300);
  server.argv.clear(); server.find("/api/svc", HTTP_GET)->fn(); JsonDocument d; deserializeJson(d, server.body);
  std::cout << "nach 11 min: pm25 stale=" << d["services"][0]["stale"].as<bool>() << "\n";
}
