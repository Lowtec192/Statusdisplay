#include "../Statusdisplay/Statusdisplay.ino"
#include "../Statusdisplay/Web.cpp"
#include "HTTPClient.h"
#include "Preferences.h"
#include <iostream>
std::string screenAscii();
static void step(int ms) { for (int i = 0; i < ms / 5; i++) { loop(); delay(3); } }
static std::string st() { JsonDocument d; app.stateJson(d.to<JsonObject>());
  std::string s = d["screen"].as<String>().c_str(); if (s == "overview") s += ":" + std::to_string(d["page"].as<int>()); return s; }
int main() {
  // alte Liste (Format bis v2.0) im Flash
  g_nvs["svc/list"] = R"([{"key":"temp","icon":"thermo","type":"text","src":"BME280_temperature","dec":1,"unit":"°"},{"key":"feuchte","icon":"drop","type":"text","dec":0,"unit":"%"}])";
  WiFiClient::inbox = std::string("\x20\x02\x00\x00", 4);
  setup(); step(200);
  { JsonDocument d; app.servicesJson(d.to<JsonObject>()); std::string o; serializeJson(d["services"], o); std::cout << "migriert: " << o << "\n"; }
  std::cout << "NVS svc/cfg vorhanden: " << g_nvs.count("svc/cfg") << ", svc/list: " << g_nvs.count("svc/list") << "\n";
  // Seiten: 1 Umwelt (2 Dienste), 2 Technik (3), 3 aus
  app.onMessage("cmd/services", R"({"page_sec":4,"page_titles":true,
    "pages":[{"name":"UMWELT","on":true},{"name":"TECHNIK","on":true},{"name":"Leer","on":false}],
    "services":[{"key":"temp","icon":"thermo","type":"text","page":1,"dec":1,"unit":"°"},{"key":"feuchte","icon":"drop","type":"text","page":1,"dec":0,"unit":"%"},
      {"key":"internet","icon":"wifi","type":"state","page":2},{"key":"pi","icon":"cpu","type":"bar","page":2},{"key":"rack","icon":"thermo","type":"text","page":2,"unit":"°"},
      {"key":"x","icon":"sun","type":"state","page":3}]})");
  app.onMessage("svc/temp", "12.71"); app.onMessage("svc/feuchte", "83.9"); app.onMessage("svc/internet", "ok"); app.onMessage("svc/pi", "64"); app.onMessage("svc/rack", "27"); app.onMessage("svc/x", "ok");
  app.onMessage("cmd/mode", "overview"); step(300);
  std::cout << "Seitenname eingeblendet (" << st() << "):\n" << screenAscii();
  step(700); std::cout << "Seite 1 Werte (" << st() << "):\n" << screenAscii();
  step(4200); step(900); std::cout << "Seite 2 Werte (" << st() << "):\n" << screenAscii();
  std::cout << "fester Modus, 20 s: "; std::string last; for (int i = 0; i < 400; i++) { step(50); std::string s = st(); if (s != last) { std::cout << s << " "; last = s; } } std::cout << "\n";
  app.onMessage("cmd/mode", "auto");
  std::cout << "auto, 45 s: "; last = ""; for (int i = 0; i < 900; i++) { step(50); std::string s = st(); if (s != last) { std::cout << s << " "; last = s; } } std::cout << "\n";
  // zu viele auf einer Seite
  std::string many = "{\"services\":["; for (int i = 0; i < 9; i++) many += std::string(i ? "," : "") + "{\"key\":\"s" + std::to_string(i) + "\",\"page\":2}"; many += "]}";
  std::cout << "9 auf Seite 2: '" << app.setServices(many.c_str()).c_str() << "'\n";
  std::cout << "Blob: " << g_nvs["svc/cfg"].substr(0, 120) << "...\n";
}
