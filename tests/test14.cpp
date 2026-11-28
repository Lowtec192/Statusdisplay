#include "../Statusdisplay/Statusdisplay.ino"
#include "../Statusdisplay/Web.cpp"
#include "HTTPClient.h"
#include "Preferences.h"
#include <iostream>
std::string screenAscii();
static void step(int ms) { for (int i = 0; i < ms / 5; i++) { loop(); delay(3); } }
static std::string call(const char* path, HTTPMethod m, const std::string& body = "") {
  server.argv.clear(); server.authOk = true; server.code = 0; server.body.clear();
  if (body.size()) server.argv["plain"] = body; server.find(path, m)->fn();
  std::cout << (m == HTTP_GET ? "GET " : "POST ") << path << " " << body.substr(0, 60) << " -> " << server.code << " " << server.body.substr(0, 160) << "\n";
  return server.body;
}
int main() {
  WiFiClient::inbox = std::string("\x20\x02\x00\x00", 4);
  setup(); step(200);
  // eigenes Icon "feinstaub": drei Punktwolken
  const char* FS = R"({"name":"feinstaub","rows":["#...#...","..#...#.","#...#...","........",".#...#..","...#...#",".#...#..","........"]})";
  call("/api/icons", HTTP_POST, FS);
  call("/api/icons", HTTP_POST, R"({"name":"sun","rows":["...##...","...##...","########","########","...##...","...##...","........","........"]})");
  call("/api/icons", HTTP_POST, R"({"name":"mit leer","rows":["#","#","#","#","#","#","#","#"]})");
  call("/api/icons", HTTP_POST, R"({"name":"x","rows":["#","#"]})");
  std::cout << "NVS: " << g_nvs["icons/custom"] << "\n";
  app.onMessage("cmd/services", R"([{"key":"pm","icon":"feinstaub","type":"text"},{"key":"pv","icon":"sun","type":"bar","max":10},{"key":"z","icon":"gibtsnicht","type":"state"}])");
  app.onMessage("svc/pm", "7"); app.onMessage("svc/pv", "6"); app.onMessage("svc/z", "ok");
  app.onMessage("cmd/mode", "overview"); step(400); std::cout << screenAscii();
  // Neustart: aus NVS laden
  icons::load(); uint8_t r[8]; icons::get("feinstaub", r);
  printf("nach load: feinstaub %02x %02x %02x ... Breite %d\n", r[0], r[1], r[2], icons::width(r));
  std::string all = call("/api/icons", HTTP_GET);
  std::cout << "custom/builtin in Antwort: " << all.substr(all.find("\"custom\""), 60) << "\n";
  call("/api/icons", HTTP_POST, R"({"name":"sun","delete":true})");
  icons::get("sun", r); printf("sun wieder original: %02x %02x\n", r[0], r[1]);
  call("/api/icons", HTTP_POST, R"({"name":"sun","delete":true})");
  for (int i = 0; i < 32; i++) { std::string b = "{\"name\":\"i" + std::to_string(i) + "\",\"rows\":[\"#\",\"\",\"\",\"\",\"\",\"\",\"\",\"\"]}"; server.argv.clear(); server.argv["plain"] = b; server.find("/api/icons", HTTP_POST)->fn(); }
  std::cout << "nach 33 Icons: " << server.code << " " << server.body << "\n";
}
