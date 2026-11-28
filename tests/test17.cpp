#include "../Statusdisplay/Statusdisplay.ino"
#include "../Statusdisplay/Web.cpp"
#include "HTTPClient.h"
#include "Preferences.h"
#include <iostream>
static void step(int ms) { for (int i = 0; i < ms / 5; i++) { loop(); delay(3); } }
static std::string post(const char* path, const std::string& body) {
  server.argv.clear(); server.authOk = true; server.argv["plain"] = body; server.find(path, HTTP_POST)->fn();
  std::cout << "POST " << path << " " << body << " -> " << server.code << " " << server.body << "\n"; return server.body; }
static void list(App& a, const char* what) {
  JsonDocument d; if (std::string(what) == "inbox") a.inboxJson(d.to<JsonObject>()); else a.sensorJson(d.to<JsonObject>());
  std::cout << "  " << what << " (" << d["values"].size() << "): ";
  for (JsonObject v : d["values"].as<JsonArray>()) {
    std::string k = v[std::string(what) == "inbox" ? "key" : "type"].as<String>().c_str();
    if (k[0] == 'x' || k[0] == 'T') continue;                       // Flut-Eintraege ausblenden
    std::cout << k << (v["pinned"].as<bool>() ? "📌" : "") << (v["mapped"].as<bool>() || v["used"].as<bool>() ? "[Dienst]" : "") << (v["seen"].as<bool>() ? "=" + std::string(v["value"].as<String>().c_str()) : "=(ungesehen)") << " ";
  }
  std::cout << "\n";
}
static void sensor(App& a, const std::string& type, const std::string& val) {
  JsonDocument d; deserializeJson(d, "{\"sensordatavalues\":[{\"value_type\":\"" + type + "\",\"value\":\"" + val + "\"}]}"); a.sensorInput(d.as<JsonVariantConst>()); }
int main() {
  WiFiClient::inbox = std::string("\x20\x02\x00\x00", 4); g_nvs["net/ssid"] = "Lowies Bude";
  setup(); step(200);
  app.onMessage("cmd/services", R"([{"key":"pv","icon":"sun","type":"bar"},{"key":"temp","icon":"thermo","type":"text","src":"SDS_P2"}])");
  app.svcInput("pv", "6200", "MQTT"); app.svcInput("heizung", "21.5", "REST"); app.svcInput("router", "ok", "MQTT");
  sensor(app, "SDS_P1", "3.1"); sensor(app, "SDS_P2", "0.9"); sensor(app, "GPS_lat", "50.8");
  post("/api/pin", R"({"list":"inbox","key":"heizung","pin":true})");
  post("/api/pin", R"({"list":"sensor","key":"SDS_P1","pin":true})");
  post("/api/pin", R"({"list":"quatsch","key":"a","pin":true})");
  std::cout << "NVS pins: " << g_nvs["pins/cfg"] << "\n";
  for (int i = 0; i < 40; i++) { delay(2); app.svcInput("x" + String(i), "1", "MQTT"); sensor(app, "T" + std::to_string(i), "1"); }
  std::cout << "nach 40 neuen Namen:\n"; list(app, "inbox"); list(app, "sensor");
  std::cout << "Neustart:\n"; App a2(disp, net, rss); a2.begin(); list(a2, "inbox"); list(a2, "sensor");
  a2.svcInput("heizung", "22.0", "MQTT"); sensor(a2, "SDS_P1", "4.2");
  std::cout << "nach Empfang:\n"; list(a2, "inbox"); list(a2, "sensor");
  a2.inboxClear(); std::cout << "nach Leeren:\n"; list(a2, "inbox");
  post("/api/pin", R"({"list":"inbox","key":"heizung","pin":false})");
  std::cout << "NVS pins: " << g_nvs["pins/cfg"] << "\n";
}
