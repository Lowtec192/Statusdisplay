#include "../Statusdisplay/Statusdisplay.ino"
#include "../Statusdisplay/Web.cpp"
#include "HTTPClient.h"
#include "Preferences.h"
#include <iostream>
static void step(int ms) { for (int i = 0; i < ms / 5; i++) { loop(); delay(3); } }
static void brokerSend(const std::string& topic, const std::string& payload) {
  std::string body; body += (char)(topic.size() >> 8); body += (char)(topic.size() & 0xff); body += topic; body += payload;
  std::string pk; pk += (char)0x30; size_t len = body.size();
  do { uint8_t b = len % 128; len /= 128; if (len) b |= 0x80; pk += (char)b; } while (len);
  WiFiClient::inbox += pk + body;
}
static void rest(const std::string& path, const std::string& body) {
  server.argv.clear(); server.authOk = true; server.argv["plain"] = body; server.curUri = path; server.curMethod = HTTP_POST; server.nf();
  std::cout << "POST " << path << " [" << body << "] -> " << server.code << " " << server.body << "\n";
}
static void show() { server.argv.clear(); server.find("/api/inbox", HTTP_GET)->fn(); std::cout << server.body << "\n"; }
int main() {
  WiFiClient::inbox = std::string("\x20\x02\x00\x00", 4); g_nvs["net/ssid"] = "Lowies Bude";
  setup(); step(300);
  app.onMessage("cmd/services", R"([{"key":"pv","icon":"sun","type":"bar","max":10000}])");
  brokerSend("statusdisplay/svc/pv", "6200"); brokerSend("statusdisplay/svc/pv", "6300");
  brokerSend("statusdisplay/svc/netzbezug", "-850"); brokerSend("statusdisplay/svc/router", "ok");
  step(200);
  rest("/api/svc/heizung", "{\"v\":21.5,\"s\":\"warn\"}");
  rest("/api/svc/pv", "6400");
  show();
  for (int i = 0; i < 40; i++) { app.svcInput(String("x") + String(i), "1", "MQTT"); delay(1); }
  server.argv.clear(); server.find("/api/inbox", HTTP_GET)->fn(); JsonDocument d; deserializeJson(d, server.body);
  std::cout << "nach 44 Namen: " << d["values"].size() << " Eintraege, pv noch drin: " << (server.body.find("\"pv\"") != std::string::npos) << "\n";
  server.argv.clear(); server.find("/api/inbox", HTTP_POST)->fn(); show();
}
