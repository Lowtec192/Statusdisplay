#include "../Statusdisplay/Statusdisplay.ino"
#include "../Statusdisplay/Web.cpp"
#include "HTTPClient.h"
#include "Preferences.h"
#include <iostream>
#include <execinfo.h>
#include <csignal>
#include <unistd.h>
static void bt(int){void* a[40];int n=backtrace(a,40);backtrace_symbols_fd(a,n,2);_exit(1);}
std::string screenAscii();
static void step(int ms) { for (int i = 0; i < ms / 5; i++) { loop(); delay(3); } }
static void call(const char* path, HTTPMethod m, const std::string& body = "") {
  server.argv.clear(); server.code = 0; server.body.clear(); server.hdrs.clear();
  if (body.size()) server.argv["plain"] = body;
  auto* r = server.find(path, m); if (!r) { std::cout << "ROUTE FEHLT " << path << "\n"; return; }
  r->fn();
  std::cout << (m == HTTP_GET ? "GET " : "POST ") << path << " " << body << " -> " << server.code << " "
            << (server.body.size() > 400 ? server.body.substr(0, 400) + "..." : server.body)
            << (server.hdrs.count("Location") ? " Location=" + server.hdrs["Location"] : "") << "\n";
}
int main() {
  signal(SIGTERM, bt);
  // 1) Erststart mit Platzhalter-SSID aus config.h -> sofort Hotspot
  WiFiClient::inbox = std::string("\x20\x02\x00\x00", 4);
  std::cerr<<"CP0\n"; setup(); std::cerr<<"CP1\n"; step(300); std::cerr<<"CP2\n";
  std::cout << "Hotspot an: " << WiFi.ap << " Name=" << WiFi.apName << " PW=" << WiFi.apPw << "\n";
  WiFi.st = 0;   // kein WLAN
  std::cerr<<"CP3\n"; step(2500); std::cerr<<"CP4\n"; std::cout << "Display (Setup-Hinweis):\n" << screenAscii();
  call("/", HTTP_GET);
  server.nf(); std::cout << "fremde URL (captive) -> " << server.code << " " << server.hdrs["Location"] << "\n";
  call("/settings", HTTP_GET); std::cout << "  (Seite " << server.body.size() << " Bytes)\n";
  call("/app.css", HTTP_GET); std::cout << "  (CSS " << server.body.size() << " Bytes)\n";
  call("/api/settings", HTTP_GET);
  call("/api/scan", HTTP_POST); call("/api/scan", HTTP_GET);
  // 2) Validierung
  call("/api/settings", HTTP_POST, "{\"ssid\":\"\"}");
  call("/api/settings", HTTP_POST, "{\"ssid\":\"Lowies Bude\",\"pass\":\"kurz\"}");
  call("/api/settings", HTTP_POST, "{\"ssid\":\"Lowies Bude\",\"pass\":\"geheim123\",\"host\":\"Rack Display\"}");
  call("/api/settings", HTTP_POST, "{\"ssid\":\"Lowies Bude\",\"pass\":\"geheim123\",\"mqtt_base\":\"a/#\"}");
  // 3) gueltig speichern -> Neustart
  call("/api/settings", HTTP_POST, "{\"ssid\":\"Lowies Bude\",\"pass\":\"geheim123\",\"host\":\"rack-display\",\"ext_ant\":true,"
       "\"mqtt_host\":\"10.0.0.5\",\"mqtt_port\":1884,\"mqtt_user\":\"disp\",\"mqtt_pass\":\"pw\",\"mqtt_base\":\"rack/display\"}");
  step(1500); std::cout << "Neustart ausgeloest: " << ESP.restarted << "\n";
  for (auto& kv : g_nvs) if (kv.first.rfind("net/", 0) == 0) std::cout << "  NVS " << kv.first << " = " << kv.second << "\n";
  // 4) "Neustart": Settings neu laden, Passwort leer lassen = unveraendert
  Settings s2; s2.load();
  JsonDocument d; s2.toJson(d.to<JsonObject>()); std::string o; serializeJson(d, o); std::cout << "geladen: " << o << "\n";
  JsonDocument u; u["ssid"] = "Lowies Bude"; u["pass"] = ""; u["host"] = "rack-display";
  std::cout << "leeres PW -> err='" << s2.fromJson(u.as<JsonVariantConst>()).c_str() << "' pass bleibt=" << s2.pass.c_str() << "\n";
  // 5) WLAN kommt -> Hotspot geht nach 30 s ohne Clients aus
  ESP.restarted = false; WiFi.st = WL_CONNECTED; step(1000);
  std::cout << "WLAN da, Hotspot noch: " << WiFi.ap << "\n"; step(32000); std::cout << "nach 30 s Hotspot: " << WiFi.ap << "\n";
  // 6) WLAN faellt spaeter aus -> Hotspot nach 30 s, Display bleibt normal (kein Setup-Text)
  WiFi.st = 0; step(31000);
  std::cout << "Ausfall: Hotspot=" << WiFi.ap << " everConnected=" << net.everConnected() << "\n" << screenAscii();
}
