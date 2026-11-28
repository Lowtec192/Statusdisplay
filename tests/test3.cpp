#include "../Statusdisplay/Statusdisplay.ino"
#include "../Statusdisplay/Web.cpp"      // fuer Zugriff auf 'server'
#include "HTTPClient.h"
#include <iostream>
std::string screenAscii();
static void step(int ms) { for (int i = 0; i < ms / 5; i++) { loop(); delay(3); } }
static void req(const char* path, HTTPMethod m, const std::string& body = "") {
  server.argv.clear(); server.code = 0; server.body.clear(); server.authRequested = false;
  if (body.size()) server.argv["plain"] = body;
  auto* r = server.find(path, m);
  if (!r) { std::cout << "ROUTE FEHLT " << path << "\n"; return; }
  r->fn();
  std::cout << (m == HTTP_GET ? "GET " : "POST ") << path << " -> " << server.code << " " << server.body.substr(0, 300) << "\n";
}
int main() {
  WiFiClient::inbox = std::string("\x20\x02\x00\x00", 4);
  setup(); step(200);
  // Seite + Auth
  server.authOk = false; req("/", HTTP_GET); std::cout << "Auth angefordert: " << server.authRequested << "\n";
  server.authOk = true; server.argv.clear(); server.find("/", HTTP_GET)->fn();
  std::cout << "Seite: " << server.code << " " << server.ctype << " " << server.body.size() << " Bytes\n";
  app.onMessage("svc/pv", "6200"); app.onMessage("svc/server", "{\"s\":\"warn\"}");
  req("/api/text", HTTP_POST, "{\"text\":\"Hallo vom Browser\",\"prio\":false,\"repeat\":1}");
  req("/api/text", HTTP_POST, "{\"text\":\"\"}");
  req("/api/cmd", HTTP_POST, "{\"mode\":\"overview\",\"brightness\":7}");
  req("/api/cmd", HTTP_POST, "kaputt");
  g_http["http://feed.test/a"] = {200, "", "<rss><item><title>Titel A</title></item><item><title>Titel B</title></item></rss>"};
  req("/api/rss", HTTP_POST, "{\"url\":\"http://feed.test/a\",\"name\":\"X\",\"interval\":5,\"items\":3,\"per_cycle\":1,\"enabled\":true}");
  step(4000);
  req("/api/state", HTTP_GET);
  std::cout << server.body << "\n";
  // Firmware-Upload
  auto* u = server.find("/update", HTTP_POST);
  server.clen = 4000;
  server.up.status = UPLOAD_FILE_START; server.up.filename = "fw.bin"; u->ufn();
  for (int i = 1; i <= 3; i++) { server.up.status = UPLOAD_FILE_WRITE; server.up.currentSize = 1000; server.up.totalSize = i * 1000; u->ufn(); }
  std::cout << "waehrend Upload:\n" << screenAscii();
  std::cout << "updating=" << web.updating() << "\n";
  server.up.status = UPLOAD_FILE_END; u->ufn(); u->fn();
  std::cout << "Upload-Antwort " << server.code << " " << server.body << " restart=" << ESP.restarted << " geschrieben=" << Update.written << "\n";
  // fehlgeschlagener Upload
  ESP.restarted = false; Update.failEnd = true;
  server.up.status = UPLOAD_FILE_START; u->ufn(); server.up.status = UPLOAD_FILE_WRITE; u->ufn(); server.up.status = UPLOAD_FILE_END; u->ufn(); u->fn();
  std::cout << "Fehler-Upload " << server.code << " " << server.body << " restart=" << ESP.restarted << " updating=" << web.updating() << "\n";
  // ohne Login
  server.authOk = false; server.up.status = UPLOAD_FILE_START; u->ufn(); u->fn();
  std::cout << "Upload ohne Login -> " << server.code << "\n";
  // ArduinoOTA
  server.authOk = true;
  ArduinoOTA.s(); ArduinoOTA.p(600, 1000); std::cout << "ArduinoOTA 60%:\n" << screenAscii();
  return 0;
}
