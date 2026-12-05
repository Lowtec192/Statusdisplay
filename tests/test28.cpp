// 3.27: Lauftext-Tempo (Einstellung + "speed" je Text), Summer-Typ aktiv/passiv, RTTTL-Melodien, Klipper/Moonraker
#include "../Statusdisplay/Statusdisplay.ino"
#include "../Statusdisplay/Web.cpp"
#include "HTTPClient.h"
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
static void run(int ms) { for (int t = 0; t < ms; t += 2) { loop(); delay(2); } }
// Pixelschritte zaehlen: wie oft sich das Bild in ms aendert
static int steps(int ms) {
  std::string last; int n = 0;
  uint32_t t0 = millis();
  while (millis() - t0 < (uint32_t)ms) {
    loop(); delay(1);
    std::string f((const char*)disp.frame(), disp.frameBytes());
    if (!last.empty() && f != last) n++;
    last = f;
  }
  return n;
}
// lange Wartezeiten: MQTT-Attrappe beantwortet Pings, sonst haengt PubSubClient (millis steht in connect())
static void runLong(int ms) {
  for (int t = 0; t < ms; t += 50) {
    if (WiFiClient::inbox.empty()) WiFiClient::inbox = std::string("\xD0\x00", 2);
    loop(); delay(50);
  }
}
static bool ok(const std::string& r) { return r.find("\"ok\":true") != std::string::npos; }
static std::string moon(const char* state, float prog, float dur, const char* file = "benchy.gcode") {
  char b[700];
  snprintf(b, sizeof b, "{\"result\":{\"eventtime\":1,\"status\":{\"print_stats\":{\"state\":\"%s\",\"filename\":\"%s\",\"print_duration\":%.0f,"
           "\"total_duration\":%.0f,\"message\":\"\",\"info\":{\"current_layer\":12,\"total_layer\":80}},\"virtual_sdcard\":{\"progress\":%.3f},"
           "\"display_status\":{\"progress\":%.3f,\"message\":null},\"extruder\":{\"temperature\":214.6,\"target\":215.0},"
           "\"heater_bed\":{\"temperature\":59.8,\"target\":60.0}}}}", state, file, dur, dur + 60, prog, prog);
  return b;
}

int main() {
  WiFiClient::inbox = std::string("\x20\x02\x00\x00", 4);
  g_nvs["net/ssid"] = "Lowies Bude";
  setup();
  run(300);

  // ---------------------------------------------------------------- 1. Tempo
  CHECK(app.scrollMs == SCROLL_MS, "Tempo: Standard 30 ms/Pixel");
  CHECK(!ok(req("/api/cmd", HTTP_POST, R"({"scroll_ms":5})")) && ok(req("/api/cmd", HTTP_POST, R"({"scroll_ms":20})")),
        "Tempo: 5 abgelehnt, 20 gesetzt");
  CHECK(app.scrollMs == 20 && g_nvs["app/speed"] == "20" && req("/api/state", HTTP_GET, "").find("\"scroll_ms\":20") != std::string::npos,
        "Tempo gespeichert und in /api/state");
  req("/api/text", HTTP_POST, R"({"text":"Ein langer Lauftext fuer das Tempo, der deutlich breiter als das Display ist","prio":true})");
  run(200);
  int sGlobal = steps(2000);
  CHECK(!ok(req("/api/text", HTTP_POST, R"({"text":"x","prio":true,"speed":500})")), "speed 500 je Text abgelehnt");
  req("/api/text", HTTP_POST, R"({"text":"Ein langer Lauftext fuer das Tempo, der deutlich breiter als das Display ist","prio":true,"speed":80})");
  run(200);
  int sText = steps(2000);
  std::cout << "Pixelschritte in 2 s: Einstellung 20 ms -> " << sGlobal << ", Text mit speed 80 -> " << sText << "\n";
  CHECK(sGlobal >= 95 && sGlobal <= 101, "Prio-Text laeuft mit der Einstellung (20 ms/Pixel = 100 Schritte in 2 s)");
  CHECK(sText >= 23 && sText <= 26, "speed:80 im Text ueberschreibt die Einstellung (25 Schritte in 2 s)");
  CHECK(app.prioSpeed == 80 && g_nvs["app/prioSpeed"] == "80", "Tempo des Prio-Texts bleibt ueber Neustart");
  req("/api/cmd", HTTP_POST, R"({"prio_clear":true})");

  // ---------------------------------------------------------------- 3. RTTTL
  int n = 0;
  CHECK(Beeper::rtttlCheck("Tetris:d=4,o=5,b=160:e6,8b,8c6,8d6,16e6,16d6,8c6,8b,a,8a,8c6,e6,8d6,8c6,b,8b,8c6,d6,e6,c6,a,2a", &n) == "" && n == 22,
        "RTTTL: Tetris gelesen (22 Noten)");
  CHECK(Beeper::rtttlCheck("kaputt").length() && Beeper::rtttlCheck("x:d=4,o=5,b=100:3c").length() && Beeper::rtttlCheck("x:d=4,o=5,b=100:c,q").length(),
        "RTTTL: Fehler erkannt (Format, Notenlaenge 3, Note q)");
  std::string r = req("/api/hw", HTTP_POST, R"({"action":"save","buzzer":2,"restart":false})");
  CHECK(ok(r) && beeper.present() && !beeper.active(), "passiver Summer an D2");
  g_tones.clear();
  CHECK(ok(req("/api/beep", HTTP_POST, R"({"rtttl":"A:d=4,o=4,b=60:a,p,8a5"})")), "REST {rtttl} spielt");
  run(2700);
  bool a440 = false, a880 = false;
  for (auto& t : g_tones) { if (t.f == 440) a440 = true; if (t.f == 880) a880 = true; }
  CHECK(a440 && a880, "RTTTL-Frequenzen: a4 = 440 Hz, a5 = 880 Hz");
  CHECK(!ok(req("/api/beep", HTTP_POST, R"({"melodies":{"info":"so nicht"}})")), "kaputte Melodie wird nicht gespeichert");
  CHECK(ok(req("/api/beep", HTTP_POST, R"({"melodies":{"info":"Pling:d=16,o=6,b=200:c,e,g"}})")) && g_nvs["beep/m1"] == "Pling:d=16,o=6,b=200:c,e,g",
        "eigene Melodie fuer \"info\" gespeichert");
  g_tones.clear();
  req("/api/beep", HTTP_POST, R"({"play":"info"})");
  run(400);
  bool c6 = false;
  for (auto& t : g_tones) if (t.f >= 1045 && t.f <= 1047) c6 = true;
  CHECK(c6, "Muster \"info\" spielt jetzt die eigene Melodie (c6 = 1047 Hz)");
  CHECK(req("/api/beep", HTTP_GET, "").find("Pling:") != std::string::npos, "Melodien in GET /api/beep");

  // ---------------------------------------------------------------- 2. aktiver Summer
  r = req("/api/hw", HTTP_POST, R"({"action":"save","buzzer_type":"active_low","restart":false})");
  CHECK(ok(r) && beeper.active() && g_nvs["hw/buzt"] == "2", "Summer-Typ aktiv (LOW = an) gespeichert und uebernommen");
  CHECK(!ok(req("/api/hw", HTTP_POST, R"({"action":"save","buzzer_type":"laut"})")), "unbekannter Summer-Typ abgelehnt");
  g_watchPin = 2; g_pinEv.clear(); g_tones.clear();
  req("/api/beep", HTTP_POST, R"({"melodies":{"info":""}})");
  req("/api/beep", HTTP_POST, R"({"play":"fehler"})");
  run(600);
  int lows = 0;
  for (auto& e : g_pinEv) if (e.second == LOW) lows++;
  CHECK(lows == 2 && g_tones.empty() && !g_pinEv.empty() && g_pinEv.back().second == HIGH, "aktiv: \"fehler\" = zweimal an (LOW), danach aus (HIGH), keine PWM");
  g_pinEv.clear();
  req("/api/beep", HTTP_POST, R"({"rtttl":"R:d=8,o=5,b=200:c,c,c"})");
  run(800);
  lows = 0;
  for (auto& e : g_pinEv) if (e.second == LOW) lows++;
  CHECK(lows == 3, "aktiv: Melodie wird zum Rhythmus (3 Noten = 3x piep)");
  CHECK(req("/api/hw", HTTP_GET, "").find("\"buzzer_type\":\"active_low\"") != std::string::npos, "GET /api/hw nennt den Typ");
  g_watchPin = -1;

  // ---------------------------------------------------------------- 4. Klipper
  CHECK(Klipper::url("192.168.1.20") == "http://192.168.1.20:7125/printer/objects/query?print_stats&virtual_sdcard&display_status&extruder&heater_bed" &&
        Klipper::url("drucker.local:80/").startsWith("http://drucker.local:80/printer"), "Moonraker-Adresse: Standardport 7125, eigener Port bleibt");
  CHECK(Klipper::slug("AM8 Heavy") == "am8_heavy" && Klipper::slug("Drücker!") == "druecker" && Klipper::duration(4800) == "1:20 h", "Namen und Dauer");
  CHECK(!ok(req("/api/klipper", HTTP_POST, R"({"printers":[{"name":"A","host":"1.2.3.4"},{"name":"a","host":"1.2.3.5"}]})")), "gleiche Namen abgelehnt");
  std::string url = std::string(Klipper::url("192.168.1.20").c_str());
  g_http[url] = {200, "", moon("printing", 0.25, 1200)};
  CHECK(ok(req("/api/klipper", HTTP_POST, R"({"printers":[{"name":"AM8","host":"192.168.1.20","key":"geheim","on":true}]})")), "Drucker gespeichert");
  run(300);
  CHECK(g_httpHdr["X-Api-Key"] == "geheim", "API-Key geht als X-Api-Key mit");
  JsonDocument k; deserializeJson(k, req("/api/klipper", HTTP_GET, ""));
  std::string ks; serializeJson(k, ks); std::cout << ks << "\n";
  JsonObject p0 = k["printers"][0];
  CHECK(p0["state"] == "printing" && p0["progress"] == 25 && p0["remain"] == "1:00 h" && p0["nozzle"] == 214.6f && p0["layer"] == 12 && p0["key"] == "********",
        "Status: druckt 25 %, Rest 1:00 h, Duese, Schicht; Key nicht im Klartext");
  { JsonDocument st; deserializeJson(st, req("/api/status", HTTP_GET, ""));
    CHECK(st["klipper"][0]["name"] == "AM8" && st["klipper"][0]["progress"] == 25 && st["klipper"][0]["remain"] == "1:00 h" &&
          st["klipper"][0]["key"].isNull() && st["klipper"][0]["host"].isNull(), "/api/status: Drucker fuer ioBroker (ohne Host/Key)");
    CHECK(st["scroll_ms"].is<int>() && st["board"] == "XIAO ESP32-C6" && !st["load"].isNull() && !st["fps"].isNull(),
          "/api/status: Tempo, Board, Last, fps"); }
  JsonDocument sv; deserializeJson(sv, req("/api/sensor", HTTP_GET, ""));
  std::string svs; serializeJson(sv, svs);
  CHECK(svs.find("\"kl_am8\"") != std::string::npos && svs.find("kl_am8_duese") != std::string::npos && svs.find("kl_am8_rest") != std::string::npos,
        "Messwerte kl_am8, kl_am8_duese, kl_am8_rest als Quellen");
  CHECK(svs.find("25% 1:00 h") != std::string::npos, "kl_am8 = Fortschritt mit Restzeit");
  // pausiert -> Stoerung
  g_http[url] = {200, "", moon("paused", 0.5, 2400)};
  req("/api/klipper", HTTP_POST, R"({"action":"refresh"})");
  run(1500);
  CHECK(req("/api/beep", HTTP_GET, "").find("AM8: Druck pausiert") != std::string::npos, "pausiert -> Stoerung");
  // fertig -> Lauftext + Ton
  g_http[url] = {200, "", moon("complete", 1.0, 4800)};
  g_tones.clear();
  req("/api/klipper", HTTP_POST, R"({"action":"refresh"})");
  run(1500);
  std::string st = req("/api/state", HTTP_GET, "");
  CHECK(st.find("AM8: Druck fertig - benchy.gcode (1:20 h)") != std::string::npos, "fertig -> Lauftext mit Datei und Dauer");
  CHECK(req("/api/beep", HTTP_GET, "").find("pausiert") == std::string::npos, "Stoerung nach dem Druck wieder weg");
  // nicht erreichbar
  g_http.erase(url);
  req("/api/klipper", HTTP_POST, R"({"action":"refresh"})");
  run(300);
  deserializeJson(k, req("/api/klipper", HTTP_GET, ""));
  CHECK(k["printers"][0]["error"] == "nicht erreichbar" && k["printers"][0]["reachable"] == false, "Drucker aus: \"nicht erreichbar\"");
  // Key bleibt bei "********"
  CHECK(ok(req("/api/klipper", HTTP_POST, R"({"printers":[{"name":"AM8","host":"192.168.1.20","key":"********","on":true}]})")) &&
        klip.printers[0].key == "geheim", "\"********\" laesst den API-Key unveraendert");
  CHECK(g_nvs["klip/cfg"].find("geheim") != std::string::npos, "Drucker im Flash");

  // ---------------------------------------------------------------- RSS nur, wenn ein Display leuchtet
  g_http["http://feed.test/r"] = {200, "", "<rss><channel><item><title>Eins</title></item><item><title>Zwei</title></item></channel></rss>"};
  req("/api/rss", HTTP_POST, R"({"feeds":[{"name":"T","url":"http://feed.test/r","enabled":true}],"interval":1,"enabled":true})");
  req("/api/cmd", HTTP_POST, R"({"clear":true})");   // kein Lauftext mehr, der den Abruf aufschiebt
  runLong(5000);
  int g0 = g_httpGets["http://feed.test/r"];
  req("/api/cmd", HTTP_POST, R"({"mode":"off"})");
  runLong(150000);
  int g1 = g_httpGets["http://feed.test/r"];
  req("/api/cmd", HTTP_POST, R"({"mode":"auto"})");
  runLong(5000);
  int g2 = g_httpGets["http://feed.test/r"];
  std::cout << "RSS-Abrufe: an " << g0 << ", nach 2,5 min aus " << g1 << ", wieder an " << g2 << "\n";
  CHECK(g0 >= 1 && g1 == g0, "Display aus: keine RSS-Abrufe (Intervall 1 min, 2,5 min gewartet)");
  CHECK(g2 > g1, "Display wieder an: Schlagzeilen werden gleich geholt");
  req("/api/cmd", HTTP_POST, R"({"mode":"off"})");
  req("/api/rss_refresh", HTTP_POST, "");
  runLong(1000);
  CHECK(g_httpGets["http://feed.test/r"] > g2, "\"jetzt abrufen\" geht auch bei dunklem Display");
  std::cout << (fails ? "FEHLER " : "ALLES OK ") << fails << "\n";
  return fails ? 1 : 0;
}
