// Paket C: Dienst-Typ "Verlauf" (Mini-Graph) und externe Taster
#include <string>
#include <map>
#include <vector>
#include <deque>
#include <functional>
#include <memory>
#include <algorithm>
#include <atomic>
#define private public            // Test schaut in App (mode, brightOverride)
#include "../Statusdisplay/Statusdisplay.ino"
#include "../Statusdisplay/Web.cpp"
#include "Preferences.h"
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
static void runLong(int ms) { for (int t = 0; t < ms; t += 5000) { WiFiClient::inbox = std::string("\xD0\x00", 2); run(std::min(5000, ms - t)); } }
static std::string U(const String& s) { return std::string(s.c_str()); }
static int colHeight(int x) { int h = 0; for (int y = 0; y < 8; y++) if (disp.getPixel(x, y)) h++; return h; }

int main() {
  WiFiClient::inbox = std::string("\x20\x02\x00\x00", 4);
  g_nvs["net/ssid"] = "Lowies Bude";
  setup();
  run(300);

  // ================================================================ Verlauf
  CHECK(ok(req("/api/services", HTTP_POST, R"({"services":[{"key":"temp","icon":"thermo","type":"graph","span":15,"min":0,"max":0,"page":1}]})")),
        "Dienst Typ graph, 15 min, Skala automatisch");
  JsonDocument sv; deserializeJson(sv, req("/api/services", HTTP_GET, ""));
  CHECK(sv["services"][0]["type"] == "graph" && sv["services"][0]["span"] == 15, "/api/services: type graph, span");
  req("/api/cmd", HTTP_POST, R"({"mode":"overview"})");
  run(300);
  CHECK((disp.getPixel(92, 4) || disp.getPixel(93, 4)) && colHeight(93) <= 1 && colHeight(92) <= 1, "ohne Daten: gepunktete Linie");
  // 15 min / 96 Punkte = 9,375 s je Punkt; steigende Werte
  for (int k = 0; k <= 20; k++) { app.onMessage("svc/temp", String(k)); runLong(9400); }
  run(300);
  int hR = colHeight(93), hM = colHeight(85), hL = colHeight(75);
  std::cout << "Hoehen links/mitte/rechts: " << hL << " " << hM << " " << hR << "\n";
  CHECK(hR == 8 && hL >= 1 && hL < hM && hM < hR, "steigende Werte: Saeulen wachsen nach rechts, neuester ganz hoch");
  CHECK(colHeight(60) == 0, "weiter links noch leer (noch keine Werte)");
  int iconCols = 0; for (int x = 0; x < 8; x++) iconCols += colHeight(x);
  CHECK(iconCols > 0, "Icon links");
  // feste Skala 0..100: Wert 50 -> halbe Hoehe
  req("/api/services", HTTP_POST, R"({"services":[{"key":"temp","icon":"thermo","type":"graph","span":15,"min":0,"max":100,"page":1}]})");
  for (int k = 0; k < 3; k++) { app.onMessage("svc/temp", "50"); runLong(9400); }
  run(300);
  CHECK(colHeight(93) == 5 && colHeight(75) <= 2, "feste Skala 0..100: 50 = halbe Hoehe, Verlauf behalten");
  // ohne neue Werte: letzter Wert wird fortgeschrieben (Timeout 0 = nie veraltet)
  runLong(30000);
  run(300);
  CHECK(colHeight(93) == 5 && colHeight(91) == 5, "ohne neue Werte: letzter Wert gehalten");
  // anderer Zeitraum: Verlauf neu
  req("/api/services", HTTP_POST, R"({"services":[{"key":"temp","icon":"thermo","type":"graph","span":60,"min":0,"max":100,"page":1}]})");
  run(300);
  CHECK(colHeight(93) <= 1 && colHeight(92) <= 1 && colHeight(91) <= 1, "Zeitraum geaendert: Verlauf beginnt neu");
  deserializeJson(sv, req("/api/services", HTTP_POST, R"({"services":[{"key":"temp","type":"graph","span":5}]})"));
  JsonDocument sv2; deserializeJson(sv2, req("/api/services", HTTP_GET, ""));
  CHECK(sv2["services"][0]["span"] == 15, "Zeitraum mindestens 15 min");
  req("/api/services", HTTP_POST, R"({"services":[{"key":"temp","type":"bar","min":0,"max":50}]})");
  JsonDocument sv3; deserializeJson(sv3, req("/api/services", HTTP_GET, ""));
  CHECK(sv3["services"][0]["span"].isNull(), "andere Typen ohne span");

  // ================================================================ Taster
  // C6: D0 = GPIO 0, D1 = GPIO 1, D2 = GPIO 2 frei; D8 = GPIO 19 = MAX7219 CLK
  std::string r = req("/api/buttons", HTTP_POST, R"({"buttons":[{"pin":19,"short":"ack"}]})");
  CHECK(!ok(r) && r.find("MAX7219 CLK") != std::string::npos, "Pin vom MAX7219 abgelehnt");
  CHECK(!ok(req("/api/buttons", HTTP_POST, R"({"buttons":[{"pin":0},{"pin":0}]})")), "Pin doppelt abgelehnt");
  CHECK(!ok(req("/api/buttons", HTTP_POST, R"({"buttons":[{"pin":0,"short":"rakete"}]})")), "unbekannte Aktion abgelehnt");
  CHECK(!ok(req("/api/buttons", HTTP_POST, R"({"buttons":[{"pin":7}]})")), "GPIO 7 gibt es am C6 nicht an der Leiste");
  g_pinIn[1] = 0;                                    // Taster 2 schaltet nach 3,3 V: in Ruhe LOW
  CHECK(ok(req("/api/buttons", HTTP_POST, R"({"buttons":[
      {"pin":0,"name":"Kueche","short":"timer","short_arg":"2","long":"display"},
      {"pin":1,"high":true,"short":"page"},
      {"pin":2,"short":"bright"}]})")), "drei Taster gespeichert");
  CHECK(g_nvs["btn/p0"] == "0" && g_nvs["btn/p1"] == "1" && g_nvs["btn/p3"] == "255", "Pins im Flash (btn/p0..p3)");
  bool nr;
  { JsonDocument h; h["buzzer"] = 2; std::string e = U(hw.fromJson(h.as<JsonVariantConst>(), nr));
    CHECK(e.find("Taster 3") != std::string::npos, "Summer auf einen Taster-Pin abgelehnt (" + e + ")"); }
  JsonDocument hb; deserializeJson(hb, req("/api/buttons", HTTP_GET, ""));
  CHECK(hb["buttons"][0]["name"] == "Kueche" && hb["buttons"][0]["short_arg"] == "2" && hb["buttons"][1]["high"] == true && hb["buttons"][3]["pin"] == -1,
        "/api/buttons liest zurueck");

  // kurz: Timer 2 min
  WiFiClient::outbox.clear();
  g_pinIn[0] = 0; run(120); g_pinIn[0] = 1; run(60);
  CHECK(app.timerRunning() && app.timerLeft(millis()) == 120, "kurz: Timer 2 min");
  CHECK(WiFiClient::outbox.find("button/1") != std::string::npos && WiFiClient::outbox.find("short") != std::string::npos, "MQTT button/1 = short");
  // prellen: viele kurze Wechsel = ein Druck
  for (int k = 0; k < 6; k++) { g_pinIn[0] = k % 2; run(5); }
  g_pinIn[0] = 0; run(120); g_pinIn[0] = 1; run(60);
  CHECK(!app.timerRunning(), "nochmal kurz: Timer aus (Prellen zaehlt nicht doppelt)");
  JsonDocument c1; deserializeJson(c1, req("/api/buttons", HTTP_GET, ""));
  CHECK(c1["buttons"][0]["count"] == 2 && c1["buttons"][0]["last"] == "short", "Zaehler 2, zuletzt kurz");
  // lang: Display aus - schon beim Halten
  WiFiClient::outbox.clear();
  g_pinIn[0] = 0; run(800);
  CHECK(app.mode == "off", "lang (0,8 s gehalten): Display aus, schon vor dem Loslassen");
  CHECK(WiFiClient::outbox.find("long") != std::string::npos, "MQTT button/1 = long");
  run(1500); g_pinIn[0] = 1; run(60);
  CHECK(app.mode == "off" && !app.timerRunning(), "Loslassen nach langem Druck loest nichts weiter aus");
  g_pinIn[0] = 0; run(800); g_pinIn[0] = 1; run(60);
  CHECK(app.mode == "overview", "nochmal lang: Display wieder an, vorheriger Modus");
  // Taster 2 (nach 3,3 V): naechste Seite
  req("/api/services", HTTP_POST, R"({"services":[{"key":"a","type":"state","page":1},{"key":"b","type":"state","page":2}]})");
  run(100);
  JsonDocument p1; deserializeJson(p1, req("/api/state", HTTP_GET, ""));
  int pg1 = p1["app"]["page"] | 0;
  g_pinIn[1] = 1; run(100); g_pinIn[1] = 0; run(60);
  JsonDocument p2; deserializeJson(p2, req("/api/state", HTTP_GET, ""));
  int pg2 = p2["app"]["page"] | 0;
  std::cout << "Seite " << pg1 << " -> " << pg2 << "\n";
  CHECK(pg1 && pg2 && pg1 != pg2, "Taster nach 3,3 V: naechste Seite");
  // Taster 3: Helligkeit weiter (keine Lang-Aktion: auch lang = kurz)
  g_pinIn[2] = 0; run(100); g_pinIn[2] = 1; run(60);
  CHECK(app.brightOverride == 15, "Helligkeit: hell");
  g_pinIn[2] = 0; run(1200); g_pinIn[2] = 1; run(60);
  CHECK(app.brightOverride == 8, "langer Druck ohne Lang-Aktion = kurz: mittel");
  JsonDocument c3; deserializeJson(c3, req("/api/buttons", HTTP_GET, ""));
  CHECK(c3["buttons"][2]["last"] == "long", "gemeldet wird trotzdem \"long\"");
  CHECK(ok(req("/api/buttons", HTTP_POST, R"({"press":3})")) && app.brightOverride == 2, "Test-Druck per REST: dunkel");
  app.runAction("bright", "");
  CHECK(app.brightOverride == -1, "dann wieder Automatik");
  // Modus weiter
  app.mode = "auto";
  app.runAction("mode", ""); CHECK(app.mode == "clock", "Modus: auto -> Uhr");
  app.runAction("mode", ""); app.runAction("mode", ""); app.runAction("mode", "");
  CHECK(app.mode == "auto", "... Uebersicht -> News -> auto");
  CHECK(app.runAction("beep", "quak").length() && !app.runAction("beep", "ok").length(), "Ton: unbekannt abgelehnt, ok gespielt");
  // Status fuer ioBroker
  JsonDocument stt; deserializeJson(stt, req("/api/status", HTTP_GET, ""));
  CHECK(stt["buttons"].size() == 3 && stt["buttons"][0]["name"] == "Kueche" && stt["buttons"][0]["count"] == 4 && stt["buttons"][1]["name"] == "Taster 2",
        "/api/status: Taster mit Zaehlern");
  // beim Start gedrueckt: erst nach dem Loslassen zaehlen
  g_pinIn[2] = 0;
  buttons.begin();
  run(1000); g_pinIn[2] = 1; run(60);
  CHECK(app.brightOverride == -1, "beim Start gedrueckter Taster loest nichts aus");

  // Sicherung: Taster-Pins werden zwischen Boards umgerechnet (S3 D1 = GPIO 2 -> C6 D1 = GPIO 1)
  std::string b = req("/api/backup", HTTP_GET, "");
  CHECK(b.find("\"btn\"") != std::string::npos, "Sicherung enthaelt btn");
  JsonDocument s3;
  s3["type"] = "statusdisplay-backup"; s3["version"] = 1; s3["board"] = "XIAO ESP32-S3";
  const int sg[] = {1, 2, 3, 4, 5, 6, 43, 44, 7, 8, 9};
  for (int i = 0; i < 11; i++) { JsonObject p = s3["pins"].add<JsonObject>(); p["g"] = sg[i]; p["l"] = String("D") + i; }
  JsonArray a = s3["nvs"]["btn"]["p0"].to<JsonArray>(); a.add("u8"); a.add(2);
  std::string s3s; serializeJson(s3, s3s);
  r = req("/api/restore", HTTP_POST, s3s);
  CHECK(ok(r) && g_nvs["btn/p0"] == "1", "S3 -> C6: Taster-Pin ueber D1 umgerechnet");

  std::cout << (fails ? "FEHLER " : "ALLES OK ") << fails << "\n";
  return fails ? 1 : 0;
}
