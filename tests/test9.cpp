#include "../Statusdisplay/Statusdisplay.ino"
#include "../Statusdisplay/Web.cpp"
#include "HTTPClient.h"
#include "Preferences.h"
#include <iostream>
static void step(int ms) { for (int i = 0; i < ms / 5; i++) { loop(); delay(3); } }
static struct tm T(int wday, int h, int m) { struct tm t{}; t.tm_wday = wday; t.tm_hour = h; t.tm_min = m; return t; }
static const char* WD[] = {"So","Mo","Di","Mi","Do","Fr","Sa"};
static void ev(const Schedule& s, int wd, int h, int m) {
  auto r = s.eval(T(wd, h, m));
  printf("  %s %02d:%02d -> %s%d (Regel %d)\n", WD[wd], h, m, r.off ? "AUS " : "Helligkeit ", r.off ? 0 : r.bright, r.rule + 1);
}
static void call(const char* path, HTTPMethod m, const std::string& body = "") {
  server.argv.clear(); if (body.size()) server.argv["plain"] = body; server.find(path, m)->fn();
  std::cout << (m == HTTP_GET ? "GET " : "POST ") << path << " -> " << server.code << " " << server.body << "\n";
}
static std::string st(const char* k) { server.argv.clear(); server.find("/api/state", HTTP_GET)->fn(); JsonDocument d; deserializeJson(d, server.body); std::string o; serializeJson(d["app"][k], o); return o; }
extern int g_int;
int main() {
  Schedule s; s.reset();
  JsonDocument d;
  deserializeJson(d, "{\"day\":5,\"rules\":[{\"days\":127,\"from\":\"22:00\",\"to\":\"06:00\",\"act\":\"dim\",\"b\":1},"
                     "{\"days\":31,\"from\":\"08:00\",\"to\":\"16:30\",\"act\":\"off\"},"
                     "{\"days\":16,\"from\":\"23:00\",\"to\":\"07:00\",\"act\":\"dim\",\"b\":0},"
                     "{\"days\":64,\"from\":\"12:00\",\"to\":\"12:00\",\"act\":\"dim\",\"b\":9}]}");
  std::cout << "fromJson: '" << s.fromJson(d.as<JsonVariantConst>()).c_str() << "'\n";
  ev(s, 3, 21, 59); ev(s, 3, 22, 0); ev(s, 4, 5, 59); ev(s, 4, 6, 0);       // Nacht Mi->Do
  ev(s, 1, 7, 59); ev(s, 1, 8, 0); ev(s, 1, 16, 29); ev(s, 1, 16, 30);       // Werktag aus
  ev(s, 6, 9, 0);                                                            // Sa: nicht aus
  ev(s, 5, 23, 30); ev(s, 6, 6, 30); ev(s, 6, 7, 0);                         // Fr-Regel ueber Mitternacht bis Sa 07:00
  ev(s, 0, 3, 0);                                                            // So 03:00: Nachtregel (Sa) + ganzer-Tag-Regel So -> unterste gewinnt
  for (auto j : {"{\"rules\":[{\"days\":0,\"from\":\"1:00\",\"to\":\"2:00\"}]}", "{\"rules\":[{\"from\":\"25:00\",\"to\":\"2:00\"}]}",
                 "{\"rules\":[{\"from\":\"abc\",\"to\":\"2:00\"}]}"}) {
    JsonDocument e; deserializeJson(e, j); Schedule x = s; std::cout << "Fehler: " << x.fromJson(e.as<JsonVariantConst>()).c_str() << "\n";
  }
  // ---- im laufenden System
  WiFiClient::inbox = std::string("\x20\x02\x00\x00", 4);
  g_nvs["net/ssid"] = "Lowies Bude";
  setup(); step(300);
  call("/api/schedule", HTTP_GET);
  // Regel "immer aus" (ganzer Tag, alle Tage)
  call("/api/schedule", HTTP_POST, "{\"day\":6,\"prio_wake\":true,\"rules\":[{\"days\":127,\"from\":\"00:00\",\"to\":\"00:00\",\"act\":\"off\"}]}");
  step(200); std::cout << "on=" << st("on") << " sched_off=" << st("sched_off") << " Display.isOn=" << disp.isOn() << "\n";
  app.onMessage("text", "{\"text\":\"KLINGEL\",\"prio\":true}"); step(200);
  std::cout << "mit Prio: on=" << st("on") << " isOn=" << disp.isOn() << "\n";
  app.onMessage("cmd/prio_clear", "1"); step(200); std::cout << "Prio weg: isOn=" << disp.isOn() << "\n";
  call("/api/schedule", HTTP_POST, "{\"prio_wake\":false}");
  app.onMessage("text", "{\"text\":\"KLINGEL\",\"prio\":true}"); step(200);
  std::cout << "Prio ohne Wecken: isOn=" << disp.isOn() << "\n";
  app.onMessage("cmd/prio_clear", "1");
  // Regel "immer Helligkeit 3"
  call("/api/schedule", HTTP_POST, "{\"rules\":[{\"days\":127,\"from\":\"00:00\",\"to\":\"00:00\",\"act\":\"dim\",\"b\":3}]}");
  step(200); std::cout << "isOn=" << disp.isOn() << " Intensitaet=" << g_int << " rule=" << st("sched_rule") << "\n";
  app.onMessage("cmd/brightness", "11"); step(100); std::cout << "manuell 11 -> " << g_int << "\n";
  app.onMessage("cmd/brightness", "-1"); step(100); std::cout << "automatisch -> " << g_int << "\n";
  app.onMessage("cmd/mode", "off"); step(100); std::cout << "Modus off -> isOn=" << disp.isOn() << "\n";
  app.onMessage("cmd/mode", "auto"); step(100); std::cout << "Modus auto -> isOn=" << disp.isOn() << "\n";
  // MQTT + Persistenz
  app.onMessage("cmd/schedule", "{\"day\":2,\"rules\":[]}");
  Schedule l; l.load(); JsonDocument o; l.toJson(o.to<JsonObject>()); std::string os; serializeJson(o, os); std::cout << "geladen: " << os << "\n";
  call("/api/schedule", HTTP_POST, "{\"reset\":true}");
}
