#include "../Statusdisplay/Statusdisplay.ino"
#include "../Statusdisplay/Web.cpp"
#include "HTTPClient.h"
#include "Preferences.h"
#include <iostream>
static void step(int ms) { for (int i = 0; i < ms / 5; i++) { loop(); delay(3); } }
static void call(const char* path, const std::string& body) {
  server.argv.clear(); server.argv["plain"] = body; server.find(path, HTTP_POST)->fn();
  std::cout << "POST " << path << " -> " << server.code << " " << server.body << "\n";
}
int main() {
  // alte Einzel-Feed-Einstellung im Flash (Format v1.1)
  g_nvs["rss/cfg"] = "{\"enabled\":true,\"url\":\"http://a.test/rss\",\"name\":\"Alt\",\"interval\":20,\"items\":3,\"per_cycle\":1}";
  g_nvs["net/ssid"] = "Lowies Bude";
  g_http["http://a.test/rss"] = {200, "", "<rss><item><title>A1</title></item><item><title>A2</title></item><item><title>A3</title></item></rss>"};
  g_http["http://b.test/atom"] = {200, "", "<feed><entry><title>B1</title></entry><entry><title>B2</title></entry></feed>"};
  g_http["http://c.test/kaputt"] = {404, "", ""};
  WiFiClient::inbox = std::string("\x20\x02\x00\x00", 4);
  setup(); step(500);
  { JsonDocument d; rss.stateJson(d.to<JsonObject>()); std::string o; serializeJson(d, o); std::cout << "migriert: " << o << "\n"; }
  call("/api/rss", "{\"feeds\":[{\"name\":\"X\",\"url\":\"ftp://x\"}]}");
  call("/api/rss", "{\"feeds\":[{\"url\":\"http://1\"},{\"url\":\"http://2\"},{\"url\":\"http://3\"},{\"url\":\"http://4\"},{\"url\":\"http://5\"},{\"url\":\"http://6\"},{\"url\":\"http://7\"}]}");
  call("/api/rss", "{\"interval\":15,\"items\":8,\"per_cycle\":2,\"feeds\":[{\"name\":\"Alt\",\"url\":\"http://a.test/rss\"},"
       "{\"name\":\"Kaputt\",\"url\":\"http://c.test/kaputt\"},{\"name\":\"heise\",\"url\":\"http://b.test/atom\"},{\"name\":\"\",\"url\":\"\"}]}");
  step(500);
  { JsonDocument d; rss.stateJson(d.to<JsonObject>()); for (JsonObject f : d["feeds"].as<JsonArray>()) { std::string o; serializeJson(f, o); std::cout << "  " << o << "\n"; } }
  auto p = WiFiClient::outbox.rfind("{\"ok\""); std::cout << "MQTT rss/state: " << WiFiClient::outbox.substr(p, 200) << "\n";
  std::cout << "reihum:\n"; for (int i = 0; i < 5; i++) std::cout << "  " << rss.nextText().c_str() << "\n";
  // heise ausschalten -> nur noch Alt
  call("/api/rss", "{\"feeds\":[{\"name\":\"Alt\",\"url\":\"http://a.test/rss\"},{\"name\":\"Kaputt\",\"url\":\"http://c.test/kaputt\",\"enabled\":false},{\"name\":\"heise\",\"url\":\"http://b.test/atom\",\"enabled\":false}]}");
  std::cout << "heise aus:\n"; for (int i = 0; i < 3; i++) std::cout << "  " << rss.nextText().c_str() << "\n";
  // wieder an -> sofort neu laden, Titel behalten bis dahin
  call("/api/rss", "{\"feeds\":[{\"name\":\"Alt\",\"url\":\"http://a.test/rss\"},{\"name\":\"Kaputt\",\"url\":\"http://c.test/kaputt\",\"enabled\":false},{\"name\":\"heise\",\"url\":\"http://b.test/atom\",\"enabled\":true}]}");
  step(300); std::cout << "heise wieder an:\n"; for (int i = 0; i < 2; i++) std::cout << "  " << rss.nextText().c_str() << "\n";
  std::cout << "NVS: " << g_nvs["rss/cfg"] << "\n";
  // altes MQTT-Format aendert ersten Feed
  app.onMessage("cmd/rss", "{\"url\":\"http://b.test/atom\",\"name\":\"Neu\"}"); step(300);
  { JsonDocument d; rss.stateJson(d.to<JsonObject>()); std::cout << "nach altem Format: Feed0=" << d["feeds"][0]["name"].as<String>().c_str() << " Anzahl=" << d["feeds"].size() << "\n"; }
}
