#include "../Statusdisplay/Statusdisplay.ino"
#include "../Statusdisplay/Web.cpp"
#include "HTTPClient.h"
#include "Preferences.h"
#include <iostream>
#include <set>
std::string screenAscii();
static void step(int ms) { for (int i = 0; i < ms / 5; i++) { loop(); delay(3); } }
static std::string req(const char* path, HTTPMethod m, const std::string& body = "") {
  server.argv.clear(); server.code = 0; server.body.clear();
  if (body.size()) server.argv["plain"] = body;
  server.find(path, m)->fn();
  std::cout << "POST " << path << " " << body << " -> " << server.code << " " << server.body << "\n";
  return server.body;
}
static std::string stateOf(const char* key) {
  server.argv.clear(); server.find("/api/state", HTTP_GET)->fn();
  JsonDocument d; deserializeJson(d, server.body); return d["app"][key].as<String>().c_str();
}
// beobachtet, welche Bildschirme in einer Zeitspanne vorkommen
static std::set<std::string> watch(int ms) { std::set<std::string> s; for (int i = 0; i < ms / 50; i++) { step(50); s.insert(stateOf("screen")); } return s; }
static void pr(const std::set<std::string>& s) { for (auto& x : s) std::cout << x << " "; std::cout << "\n"; }
int main() {
  WiFiClient::inbox = std::string("\x20\x02\x00\x00", 4);
  setup(); step(200);
  app.onMessage("cmd/mode", "auto");
  std::cout << "auto ohne Prio, 30 s: "; pr(watch(30000));
  req("/api/text", HTTP_POST, "{\"text\":\"WARTUNG\",\"prio\":true,\"blink\":true}");
  step(100); std::cout << "Prio an:\n" << screenAscii();
  step(700); std::cout << "Prio Blinkphase aus (leer?):\n" << screenAscii();
  std::cout << "auto mit Prio, 40 s: "; pr(watch(40000));
  req("/api/text", HTTP_POST, "{\"text\":\"normaler Text waehrend Prio\"}");
  std::cout << "Queue waehrend Prio: " << stateOf("queue") << "\n";
  // Neustart: Prio muss erhalten bleiben
  App app2(disp, net, rss); app2.begin();
  { JsonDocument d; app2.stateJson(d.to<JsonObject>()); std::cout << "nach Neustart prio='" << d["prio"].as<String>().c_str() << "' blink=" << d["prio_blink"].as<bool>() << "\n"; }
  // langer Prio-Text scrollt
  app.onMessage("text", "{\"text\":\"Dieser Prio-Text ist viel zu lang fuer 96 Pixel und muss laufen\",\"prio\":true}");
  step(1000); std::string a = screenAscii(); step(500); std::cout << "langer Prio scrollt: " << (a != screenAscii()) << "\n";
  // per MQTT beenden
  app.onMessage("text", "{\"text\":\"\",\"prio\":true}");
  std::cout << "nach Beenden prio='" << stateOf("prio") << "'\n";
  step(300); std::cout << "danach zeigt: " << stateOf("screen") << " (wartender Text kommt)\n";
  req("/api/cmd", HTTP_POST, "{\"clear\":true}");
  // Schalter
  req("/api/cmd", HTTP_POST, "{\"services_on\":false}");
  std::cout << "auto ohne Dienste, 40 s: "; pr(watch(40000));
  req("/api/cmd", HTTP_POST, "{\"text_on\":false}");
  req("/api/text", HTTP_POST, "{\"text\":\"soll verworfen werden\"}");
  std::cout << "Queue bei Text aus: " << stateOf("queue") << " screen=" << stateOf("screen") << "\n";
  req("/api/text", HTTP_POST, "{\"text\":\"Prio trotz Text aus\",\"prio\":true}");
  std::cout << "Prio bei Text aus: '" << stateOf("prio") << "'\n";
  req("/api/cmd", HTTP_POST, "{\"prio_clear\":true}");
  req("/api/text", HTTP_POST, "{\"text\":\"\"}");
  std::cout << "NVS app: svcOn=" << g_nvs.count("app/svcOn") << " prio='" << g_nvs["app/prio"] << "'\n";
  App app3(disp, net, rss); app3.begin();
  { JsonDocument d; app3.stateJson(d.to<JsonObject>()); std::cout << "nach Neustart services_on=" << d["services_on"].as<bool>() << " text_on=" << d["text_on"].as<bool>() << "\n"; }
}
