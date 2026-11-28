#include "../Statusdisplay/Statusdisplay.ino"
#include "../Statusdisplay/Web.cpp"
#include "HTTPClient.h"
#include "Preferences.h"
#include <iostream>
std::string screenAscii();
static void step(int ms) { for (int i = 0; i < ms / 5; i++) { loop(); delay(3); } }
static void req(const char* path, HTTPMethod m, const std::string& body = "", bool quiet = false) {
  server.argv.clear(); server.code = 0; server.body.clear();
  if (body.size()) server.argv["plain"] = body;
  server.find(path, m)->fn();
  std::cout << (m == HTTP_GET ? "GET " : "POST ") << path << " -> " << server.code << " " << (quiet ? server.body.substr(0, 160) + " ..." : server.body) << "\n";
}
int main() {
  WiFiClient::inbox = std::string("\x20\x02\x00\x00", 4);
  setup(); step(200);
  std::cout << "NVS nach Erststart: " << g_nvs["svc/list"] << "\n";
  req("/api/services", HTTP_GET, "", true);
  std::cout << "Icons in Antwort: " << (server.body.find("\"warn\":[") != std::string::npos) << "\n";
  req("/api/services", HTTP_POST, "{\"services\":[{\"key\":\"bad key\",\"icon\":\"sun\",\"type\":\"bar\"}]}");
  req("/api/services", HTTP_POST, "{\"services\":[{\"key\":\"a\"},{\"key\":\"a\"}]}");
  req("/api/services", HTTP_POST, "{\"services\":[{\"key\":\"a\",\"type\":\"bar\",\"min\":5,\"max\":5}]}");
  req("/api/services", HTTP_POST, "{\"services\":[1,2,3,4,5,6,7,8,9]}");
  app.onMessage("svc/pv", "6200");   // Wert soll beim Umbau erhalten bleiben
  req("/api/services", HTTP_POST, "{\"services\":[{\"key\":\"pv\",\"icon\":\"sun\",\"type\":\"bar\",\"min\":0,\"max\":8000,\"timeout\":300},"
      "{\"key\":\"internet\",\"icon\":\"wifi\",\"type\":\"state\",\"timeout\":120}]}");
  app.onMessage("svc/internet", "true");
  app.onMessage("cmd/mode", "overview"); step(300); std::cout << "== 2 Dienste\n" << screenAscii();
  // MQTT-Weg mit 6 Diensten
  app.onMessage("cmd/services", "[{\"key\":\"pv\",\"icon\":\"sun\",\"type\":\"bar\",\"max\":8000},{\"key\":\"netz\",\"icon\":\"plug\",\"type\":\"text\"},"
      "{\"key\":\"internet\",\"icon\":\"wifi\",\"type\":\"state\"},{\"key\":\"pi\",\"icon\":\"cpu\",\"type\":\"bar\"},"
      "{\"key\":\"rack\",\"icon\":\"thermo\",\"type\":\"text\"},{\"key\":\"zigbee\",\"icon\":\"home\",\"type\":\"state\"}]");
  app.onMessage("svc/netz", "-850"); app.onMessage("svc/pi", "71"); app.onMessage("svc/rack", "{\"t\":\"27°\"}"); app.onMessage("svc/zigbee", "ok");
  step(300); std::cout << "== 6 Dienste\n" << screenAscii();
  // Neustart simulieren: neue App laedt aus NVS
  App app2(disp, net, rss); app2.begin();
  JsonDocument d; app2.servicesJson(d.to<JsonObject>()); std::string o; serializeJson(d["services"], o);
  std::cout << "nach Neustart: " << o << "\n";
  req("/api/services", HTTP_POST, "{\"reset\":true}");
  std::cout << "nach Reset: " << g_nvs["svc/list"] << "\n";
  return 0;
}
