// 3.35: ioBroker-Adapter per WebSocket - Anmeldung, info/ids, Werte an Dienste (Modi), Taster setzen
// Datenpunkte, Datenpunkt-Suche weiterreichen, poke bei Zustandsaenderung, /api/wstoken
#include <string>
#include <map>
#include <vector>
#include <deque>
#include <functional>
#include <memory>
#include <algorithm>
#include <atomic>
#define private public
#include "../Statusdisplay/Statusdisplay.ino"
#include "../Statusdisplay/Web.cpp"
#include "Preferences.h"
#include "WebSocketsServer.h"
#include <iostream>

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { fails++; std::cout << "FEHLER: " << msg << "\n"; } else std::cout << "ok: " << msg << "\n"; } while (0)

static std::string req(const char* path, HTTPMethod method, const std::string& body) {
  server.argv.clear(); server.authOk = true;
  if (body.size()) server.argv["plain"] = body;
  server.find(path, method)->fn();
  return server.body;
}
static bool ok(const std::string& r) { return r.find("\"ok\":true") != std::string::npos; }
static void run(int ms) { for (int t = 0; t < ms; t += 5) { loop(); delay(3); } }
static void ws(int num, const std::string& s) { iob.event(num, WStype_TEXT, (const uint8_t*)s.data(), s.size()); }
static void wsConn(int num) { iob.event(num, WStype_CONNECTED, nullptr, 0); }
static void wsGone(int num) { iob.event(num, WStype_DISCONNECTED, nullptr, 0); }
// letzte an num gesendete Nachricht mit "t":t
static std::string last(int num, const char* t) {
  std::string key = std::string("\"t\":\"") + t + "\"";
  for (auto it = g_wsOut.rbegin(); it != g_wsOut.rend(); ++it)
    if (it->num == num && it->data.find(key) != std::string::npos) return it->data;
  return "";
}
static int count(int num, const char* t) {
  std::string key = std::string("\"t\":\"") + t + "\"";
  int n = 0;
  for (auto& m : g_wsOut) if (m.num == num && m.data.find(key) != std::string::npos) n++;
  return n;
}
static JsonObject svcOf(JsonDocument& d, const char* key) {
  for (JsonObject s : d["app"]["services"].as<JsonArray>()) if (s["key"] == key) return s;
  return JsonObject();
}

int main() {
  WiFiClient::inbox = std::string("\x20\x02\x00\x00", 4);
  g_nvs["net/ssid"] = "Lowies Bude";
  setup();
  run(300);

  // ================================================================ Start
  CHECK(iob.running() && g_wsPort == 81, "WebSocket laeuft auf Port 81 (Master/Einzelgeraet)");
  CHECK(MDNS.txt.find("ws=81;") != std::string::npos && MDNS.txt.find("device=statusdisplay;") != std::string::npos, "mDNS: device=statusdisplay, ws=81");
  JsonDocument tk; deserializeJson(tk, req("/api/wstoken", HTTP_GET, ""));
  std::string token = tk["token"] | "";
  CHECK(token.size() == 16 && tk["port"] == 81 && tk["adapter"] == false, "/api/wstoken: Token, Port, noch kein Adapter");

  // ================================================================ Dienste mit Datenpunkten
  CHECK(ok(req("/api/services", HTTP_POST, R"({"services":[
     {"key":"pv","icon":"sun","type":"bar","min":0,"max":10000,"timeout":300,"iob":"fronius.0.power","iob_mode":"auto"},
     {"key":"tuer","icon":"unknown","type":"state","timeout":300,"iob":"zigbee.0.tuer.open","iob_mode":"invert"},
     {"key":"txt","icon":"unknown","type":"text","timeout":0,"iob":"0_userdata.0.text","iob_mode":"text"},
     {"key":"nur","icon":"unknown","type":"text","timeout":0}]})")), "Dienste mit ioBroker-Datenpunkten speichern");
  JsonDocument sv; deserializeJson(sv, req("/api/services", HTTP_GET, ""));
  CHECK(sv["services"][0]["iob"] == "fronius.0.power" && sv["services"][1]["iob_mode"] == "invert" && sv["services"][3]["iob"].isNull(),
        "/api/services: iob und iob_mode");
  CHECK(!ok(req("/api/services", HTTP_POST, R"({"services":[{"key":"x","type":"text","iob":"mit leerzeichen"}]})")), "ungueltige ID abgelehnt");
  CHECK(!ok(req("/api/services", HTTP_POST, std::string(R"({"services":[{"key":"x","type":"text","iob":")") + std::string(250, 'a') + R"("}]})")), "zu lange ID abgelehnt");
  CHECK(ok(req("/api/services", HTTP_POST, R"({"services":[{"key":"q","type":"text","src":"SDS_P2","iob":"a.0.b"}]})")), "Quelle + iob: geht");
  deserializeJson(sv, req("/api/services", HTTP_GET, ""));
  CHECK(sv["services"][0]["src"].isNull() && sv["services"][0]["iob"] == "a.0.b", "iob verdraengt die Sensor-Quelle");
  req("/api/services", HTTP_POST, R"({"services":[
     {"key":"pv","icon":"sun","type":"bar","min":0,"max":10000,"timeout":300,"iob":"fronius.0.power","iob_mode":"auto"},
     {"key":"tuer","icon":"unknown","type":"state","timeout":300,"iob":"zigbee.0.tuer.open","iob_mode":"invert"},
     {"key":"txt","icon":"unknown","type":"text","timeout":0,"iob":"0_userdata.0.text","iob_mode":"text"},
     {"key":"nur","icon":"unknown","type":"text","timeout":0}]})");

  // ================================================================ Anmeldung
  settings.webAuth = true; settings.webPass = "geheim123"; settings.webUser = "admin"; settings.apiKey = "k3y";
  wsConn(0);
  ws(0, R"({"t":"hello","role":"adapter","key":"falsch"})");
  CHECK(std::find(g_wsKicked.begin(), g_wsKicked.end(), 0) != g_wsKicked.end() && !iob.adapterConnected(), "falscher Schluessel: getrennt");
  wsGone(0);
  wsConn(0);
  ws(0, R"({"t":"hello","role":"adapter","key":"","user":"admin","pass":"geheim123"})");
  CHECK(iob.adapterConnected(), "Benutzer/Passwort: angemeldet");
  wsGone(0);
  wsConn(1);
  ws(1, R"({"t":"hello","role":"adapter","key":"k3y"})");
  CHECK(iob.adapterConnected(), "API-Schluessel: angemeldet");
  std::string info = last(1, "info");
  JsonDocument in; deserializeJson(in, info);
  CHECK(in["device"] == "statusdisplay" && in["version"] == FW_VERSION && in["serial"] == verbund.serial.c_str() && in["ids"].size() == 3,
        "info: device, version, serial, 3 Datenpunkte");
  CHECK(in["ids"][0] == "0_userdata.0.text" && in["ids"][2] == "zigbee.0.tuer.open", "ids sortiert");
  // Web-UI mit Token
  wsConn(2);
  ws(2, R"({"t":"hello","role":"ui","key":"falsch"})");
  CHECK(std::find(g_wsKicked.begin(), g_wsKicked.end(), 2) != g_wsKicked.end(), "Web-UI mit falschem Token: getrennt");
  wsGone(2);
  wsConn(2);
  ws(2, std::string(R"({"t":"hello","role":"ui","key":")") + token + "\"}");
  CHECK(last(2, "info").size() && last(2, "vals").size() && iob.clientCount() == 2, "Web-UI mit Token: info + vals");

  // ================================================================ Werte -> Dienste
  ws(1, R"({"t":"vals","v":{"fronius.0.power":"4200","zigbee.0.tuer.open":"true","0_userdata.0.text":"21.5","fremd.0.x":"1"}})");
  run(50);
  JsonDocument stt; deserializeJson(stt, req("/api/state", HTTP_GET, ""));
  JsonObject pv = svcOf(stt, "pv"), tuer = svcOf(stt, "tuer"), txt = svcOf(stt, "txt");
  CHECK(pv["v"] == 4200 && pv["iob"] == "fronius.0.power", "Zahl -> Balken 4200");
  CHECK(tuer["s"] == "err", "invertiert: offen (true) = Fehler");
  CHECK(txt["label"] == "21.5" && txt["v"].isNull(), "Modus Text: 21.5 bleibt Text");
  CHECK(iob.value("fremd.0.x") == nullptr && iob.vals.size() == 3, "fremde Datenpunkte werden nicht gespeichert");
  ws(1, R"({"t":"val","id":"zigbee.0.tuer.open","val":"false"})");
  run(20);
  deserializeJson(stt, req("/api/state", HTTP_GET, ""));
  CHECK(svcOf(stt, "tuer")["s"] == "ok", "val: zu = ok");
  CHECK(last(2, "val").find("zigbee.0.tuer.open") != std::string::npos, "Web-UI bekommt die Aenderung mit");
  // veraltet? Solange der Adapter verbunden ist, bleiben die Werte aktuell (frueher: Wiederholung im Adapter)
  for (int i = 0; i < 70; i++) { WiFiClient::inbox = std::string("\xD0\x00", 2); run(5000); }
  deserializeJson(stt, req("/api/state", HTTP_GET, ""));
  CHECK(svcOf(stt, "pv")["stale"] == false, "nach 6 min mit Adapter: nicht veraltet (Timeout 300 s)");

  // Umwandlung im Einzelnen
  String o;
  CHECK(App::iobPayload("true", IOB_AUTO, o) && o == "ok", "auto: true -> ok");
  CHECK(App::iobPayload("12.5", IOB_AUTO, o) && o == "12.5", "auto: Zahl bleibt");
  CHECK(App::iobPayload("", IOB_AUTO, o) && o == "{\"t\":\"\"}", "auto: leer -> leerer Text");
  CHECK(App::iobPayload("{\"a\":1}", IOB_AUTO, o) && o.startsWith("{\"t\":"), "auto: Objekt als Text");
  CHECK(App::iobPayload("3,5", IOB_VALUE, o) && o == "3.5", "Zahl: Komma geht");
  CHECK(App::iobPayload("true", IOB_VALUE, o) && o == "1", "Zahl: true -> 1");
  CHECK(!App::iobPayload("abc", IOB_VALUE, o), "Zahl: Text passt nicht");
  CHECK(App::iobPayload("warning", IOB_STATUS, o) && o == "warn", "Zustand: warning -> warn");
  CHECK(App::iobPayload("0", IOB_STATUS, o) && o == "err" && App::iobPayload("7", IOB_STATUS, o) && o == "ok", "Zustand: 0 = err, 7 = ok");
  CHECK(!App::iobPayload("vielleicht", IOB_STATUS, o), "Zustand: unbekanntes Wort passt nicht");

  // ================================================================ Dienste aendern -> ids
  int idsBefore = count(1, "ids");
  req("/api/services", HTTP_POST, R"({"services":[{"key":"pv","icon":"sun","type":"bar","min":0,"max":10000,"timeout":300,"iob":"fronius.0.power"}]})");
  run(1200);
  std::string ids = last(1, "ids");
  CHECK(count(1, "ids") == idsBefore + 1 && ids.find("fronius.0.power") != std::string::npos && ids.find("zigbee") == std::string::npos,
        "Dienst entfernt: neue ids an den Adapter");
  CHECK(iob.vals.size() == 1, "Werte nicht mehr gebrauchter Datenpunkte vergessen");
  run(1200);
  CHECK(count(1, "ids") == idsBefore + 1, "ohne Aenderung keine weiteren ids");

  // ================================================================ Taster -> Datenpunkt setzen
  CHECK(!ok(req("/api/buttons", HTTP_POST, R"({"buttons":[{"pin":1,"short":"iob"}]})")), "Taster iob ohne Datenpunkt abgelehnt");
  CHECK(ok(req("/api/buttons", HTTP_POST, R"({"buttons":[{"pin":1,"name":"Licht","short":"iob","short_id":"hue.0.flur.on","long":"iob","long_id":"0_userdata.0.szene","long_arg":"kino"}]})")),
        "Taster: kurz = Licht umschalten, lang = Szene kino");
  JsonDocument bt; deserializeJson(bt, req("/api/buttons", HTTP_GET, ""));
  CHECK(bt["buttons"][0]["short_id"] == "hue.0.flur.on" && bt["buttons"][0]["long_arg"] == "kino", "/api/buttons: short_id, long_arg");
  run(1200);
  ids = last(1, "ids");
  CHECK(ids.find("hue.0.flur.on") != std::string::npos && ids.find("0_userdata.0.szene") != std::string::npos, "Taster-Datenpunkte in den ids");
  ws(1, R"({"t":"val","id":"hue.0.flur.on","val":"false"})");
  g_pinIn[1] = 0; run(100); g_pinIn[1] = 1; run(100);
  JsonDocument set; deserializeJson(set, last(1, "set"));
  CHECK(set["id"] == "hue.0.flur.on" && set["val"] == "true", "kurz: aus -> true");
  g_pinIn[1] = 0; run(100); g_pinIn[1] = 1; run(100);
  deserializeJson(set, last(1, "set"));
  CHECK(set["val"] == "false", "nochmal kurz: (gemerkt an) -> false");
  g_pinIn[1] = 0; run(900); g_pinIn[1] = 1; run(100);
  deserializeJson(set, last(1, "set"));
  CHECK(set["id"] == "0_userdata.0.szene" && set["val"] == "kino", "lang: Szene kino");
  // Nach dem Laden aus dem Flash noch da?
  buttons.cfg[0] = ButtonCfg(); buttons.load();
  CHECK(buttons.cfg[0].shortId == "hue.0.flur.on" && buttons.cfg[0].longId == "0_userdata.0.szene", "Taster-Datenpunkte im Flash");

  // ================================================================ Suche weiterreichen
  ws(2, R"({"t":"objq","req":7,"q":"flur licht","type":"boolean","write":true})");
  JsonDocument q; deserializeJson(q, last(1, "objq"));
  CHECK(q["to"] == 2 && q["req"] == 7 && q["q"] == "flur licht" && q["max"] == 6000, "objq an den Adapter mit to und max");
  std::string objr = R"({"t":"objr","to":2,"req":7,"list":[{"id":"hue.0.flur.on","name":"Flur","type":"boolean"}],"more":false})";
  size_t before = g_wsOut.size();
  ws(1, objr);
  CHECK(g_wsOut.size() == before + 1 && g_wsOut.back().num == 2 && g_wsOut.back().data == objr, "objr ungeparst an die Web-UI");
  ws(1, R"({"t":"objr","to":4,"req":7,"list":[]})");
  CHECK(g_wsOut.size() == before + 1, "objr an unbekannten Client verworfen");
  // ohne Adapter: Fehler an die Web-UI
  wsGone(1);
  ws(2, R"({"t":"objq","req":8,"q":"x"})");
  CHECK(last(2, "objr").find("Kein ioBroker-Adapter") != std::string::npos, "ohne Adapter: Fehlermeldung");
  g_pinIn[1] = 0; run(100); g_pinIn[1] = 1; run(100);
  CHECK(count(1, "set") == 3, "ohne Adapter wird nichts gesendet");

  // ================================================================ poke
  wsConn(1);
  ws(1, R"({"t":"hello","role":"adapter","key":"k3y"})");
  req("/api/cmd", HTTP_POST, R"({"mode":"clock"})");
  run(1500);
  int p0 = count(1, "poke");
  run(1500);
  CHECK(count(1, "poke") == p0, "ohne Aenderung kein poke");
  req("/api/cmd", HTTP_POST, R"({"mode":"overview"})");
  run(1500);
  CHECK(count(1, "poke") == p0 + 1, "Modus geaendert: poke");
  req("/api/cmd", HTTP_POST, R"({"mode":"clock"})");
  run(100);
  req("/api/cmd", HTTP_POST, R"({"mode":"news"})");
  run(1500);
  int p1 = count(1, "poke");
  CHECK(p1 >= p0 + 2 && p1 <= p0 + 3, "zwei Aenderungen in 100 ms: hoechstens ein poke je Sekunde");
  run(1500);
  int p2 = count(1, "poke");
  g_pinIn[1] = 0; run(100); g_pinIn[1] = 1; run(1500);
  CHECK(count(1, "poke") == p2 + 1, "Tasterdruck: poke");

  // /api/status fuer den Adapter
  JsonDocument stx; deserializeJson(stx, req("/api/status", HTTP_GET, ""));
  CHECK(stx["iob"]["adapter"] == true && stx["iob"]["ids"] == 3 && stx["iob"]["sets"] == 4, "/api/status: iob.adapter, ids, sets");

  // Anmeldung aus: Web-UI ohne Token
  settings.webAuth = false;
  wsConn(3);
  ws(3, R"({"t":"hello","role":"ui","key":""})");
  CHECK(last(3, "info").size(), "Anmeldung aus: Web-UI ohne Token");

  std::cout << (fails ? "FEHLER: " : "ALLES OK ") << fails << "\n";
  return fails ? 1 : 0;
}
