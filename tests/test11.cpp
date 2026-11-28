#include "../Statusdisplay/Statusdisplay.ino"
#include "../Statusdisplay/Web.cpp"
#include "HTTPClient.h"
#include "Preferences.h"
#include <iostream>
static void step(int ms) { for (int i = 0; i < ms / 5; i++) { loop(); delay(3); } }
// Anfrage simulieren: Pfad (mit ?query), Methode, Body, Header, Basic-Auth ok?
static std::string req(std::string url, HTTPMethod m, const std::string& body = "", std::map<std::string,std::string> h = {}, bool basic = false) {
  server.argv.clear(); server.code = 0; server.body.clear(); server.hdrs.clear(); server.authRequested = false;
  server.reqHdrs = h; server.authOk = basic; server.curMethod = m;
  std::string path = url, q; auto p = url.find('?'); if (p != std::string::npos) { path = url.substr(0, p); q = url.substr(p + 1); }
  while (q.size()) { auto a = q.find('&'); std::string kv = q.substr(0, a); auto e = kv.find('=');
    server.argv[kv.substr(0, e)] = e == std::string::npos ? "" : kv.substr(e + 1); q = a == std::string::npos ? "" : q.substr(a + 1); }
  if (body.size()) server.argv["plain"] = body;
  server.curUri = path;
  auto* r = server.find(path, m); if (r) r->fn(); else server.nf();
  std::string out = std::to_string(server.code) + " " + server.body.substr(0, 230);
  std::cout << (m == HTTP_GET ? "GET  " : m == HTTP_POST ? "POST " : "OPT  ") << url << (body.size() ? "  [" + body + "]" : "") << "\n     -> " << out << "\n";
  return server.body;
}
int main() {
  WiFiClient::inbox = std::string("\x20\x02\x00\x00", 4); g_nvs["net/ssid"] = "Lowies Bude";
  setup(); step(300);
  std::cout << "CORS aktiv: " << server.cors << "\n";
  req("/api/state", HTTP_GET);                                   // ohne Zugang
  req("/api/apikey", HTTP_POST, "{\"action\":\"new\"}", {}, true);
  std::string key = settings.apiKey.c_str(); std::cout << "Schluessel: " << key << " (NVS " << g_nvs["api/key"] << ")\n";
  req("/api/state?apikey=falsch", HTTP_GET);
  req("/api/text?apikey=" + key + "&text=Hallo%20REST", HTTP_GET);
  std::cout << "     Queue: " << app.tickerRunning() << "\n";
  req("/api/text?apikey=" + key + "&text=KLINGEL&prio=1&blink=1", HTTP_GET);
  req("/api/cmd?apikey=" + key + "&prio_clear=1", HTTP_GET);
  req("/api/svc/pv", HTTP_POST, "6200", {{"X-API-Key", key}});
  req("/api/svc/server?apikey=" + key + "&s=err", HTTP_GET);
  req("/api/svc/temp", HTTP_POST, "{\"t\":\"21°\"}", {{"X-API-Key", key}});
  req("/api/svc/gibtsnicht?apikey=" + key + "&v=1", HTTP_GET);   // jetzt 200 mit Hinweis
  req("/api/svc/pv?apikey=" + key, HTTP_GET);
  req("/api/svc?apikey=" + key, HTTP_GET);
  req("/api/cmd?apikey=" + key + "&mode=clock&brightness=7", HTTP_GET);
  step(100); std::cout << "     Modus jetzt: "; { JsonDocument d; app.stateJson(d.to<JsonObject>()); std::cout << d["mode"].as<String>().c_str() << ", Helligkeit " << d["brightness"].as<int>() << "\n"; }
  req("/api/svc/pv", HTTP_OPTIONS);                              // CORS-Preflight ohne Zugang
  std::cout << "     Allow-Headers: " << server.hdrs["Access-Control-Allow-Headers"] << "\n";
  req("/api?apikey=" + key, HTTP_GET);
  req("/api/apikey", HTTP_POST, "{\"action\":\"clear\"}", {{"X-API-Key", key}});
  req("/api/state?apikey=" + key, HTTP_GET);                      // alter Schluessel ungueltig
  req("/api/settings", HTTP_GET, "", {}, true);
}
