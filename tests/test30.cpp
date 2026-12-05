// Paket B: Wetter (Open-Meteo), Muellabfuhr (ICS), Kurzzeit-Timer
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
static bool ok(const std::string& r) { return r.find("\"ok\":true") != std::string::npos; }
static void run(int ms) { for (int t = 0; t < ms; t += 5) { loop(); delay(3); } }
static void runLong(int ms) { for (int t = 0; t < ms; t += 5000) { WiFiClient::inbox = std::string("\xD0\x00", 2); run(5000); } }
static std::string U(const String& s) { return std::string(s.c_str()); }
static std::string sensorVal(const char* k) {
  JsonDocument d; deserializeJson(d, req("/api/sensor", HTTP_GET, ""));
  for (JsonObject v : d["values"].as<JsonArray>()) if (v["type"] == k) return v["value"].as<std::string>();
  return "<fehlt>";
}

static const char* WX = R"({"latitude":50.84,"longitude":12.92,"current":{"time":"2026-12-05T11:00","temperature_2m":3.4,"apparent_temperature":-0.6,
 "relative_humidity_2m":87,"weather_code":61,"wind_speed_10m":14.8,"wind_gusts_10m":33.1,"is_day":1},
 "daily":{"time":["2026-12-05"],"weather_code":[63],"temperature_2m_max":[4.6],"temperature_2m_min":[-1.2],
 "precipitation_probability_max":[80],"precipitation_sum":[3.2],"sunrise":["2026-12-05T07:51"],"sunset":["2026-12-05T15:56"]}})";

int main() {
  WiFiClient::inbox = std::string("\x20\x02\x00\x00", 4);
  g_nvs["net/ssid"] = "Lowies Bude";
  setup();
  run(300);

  // ================================================================ Wetter
  WxData w;
  CHECK(Weather::parse(WX, w) == "" && w.temp == 3.4f && w.code == 61 && w.dayCode == 63 && w.tmax == 4.6f && w.rainProb == 80 &&
        U(w.sunrise) == "07:51" && U(w.sunset) == "15:56", "Open-Meteo-Antwort lesen");
  CHECK(Weather::parse("<html>", w).length() && Weather::parse(R"({"error":true,"reason":"Latitude must be in range"})", w).indexOf("Latitude") >= 0,
        "Fehlerantworten erkannt");
  CHECK(std::string(Weather::codeIcon(0, true)) == "sun" && std::string(Weather::codeIcon(0, false)) == "moon" && std::string(Weather::codeIcon(2, true)) == "cloudsun" &&
        std::string(Weather::codeIcon(45, true)) == "fog" && std::string(Weather::codeIcon(73, true)) == "snow" && std::string(Weather::codeIcon(81, true)) == "rain" &&
        std::string(Weather::codeIcon(95, true)) == "storm" && std::string(Weather::codeText(61)) == "leichter Regen", "Wettercodes -> Text und Icon");
  std::string wurl = U(Weather::url(50.8357f, 12.9214f));
  CHECK(wurl.find("http://api.open-meteo.com/v1/forecast?latitude=50.8357&longitude=12.9214&current=") == 0 && wurl.find("timezone=auto") != std::string::npos,
        "Abruf-Adresse (HTTP, ohne TLS)");
  CHECK(!ok(req("/api/weather", HTTP_POST, R"({"enabled":true})")), "ohne Ort nicht einschaltbar");
  CHECK(!ok(req("/api/weather", HTTP_POST, R"({"lat":95,"lon":10})")), "Breite 95 abgelehnt");
  g_http[wurl] = {200, "", WX};
  CHECK(ok(req("/api/weather", HTTP_POST, R"({"enabled":true,"lat":50.8357,"lon":12.9214,"place":"Chemnitz","interval":15})")), "Ort gespeichert");
  CHECK(g_nvs["wx/place"] == "Chemnitz" && g_nvs["wx/lat"] == "50.8357", "im Flash (wx)");
  run(300);
  CHECK(g_httpGets[wurl] == 1, "sofort abgerufen");
  CHECK(sensorVal("wx_temp") == "3.4" && sensorVal("wx_regen") == "80" && sensorVal("wx_boeen") == "33" && sensorVal("wx_sonnenuntergang") == "15:56",
        "Quellen wx_temp, wx_regen, wx_boeen, wx_sonnenuntergang");
  std::string jetzt = sensorVal("wx_jetzt"), heute = sensorVal("wx_heute");
  std::cout << jetzt << " | " << heute << "\n";
  CHECK(jetzt.find("3° leichter Regen") != std::string::npos && jetzt.find("\"i\":\"rain\"") != std::string::npos, "wx_jetzt: Text + Icon");
  CHECK(heute.find("-1..5° 80%") != std::string::npos, "wx_heute: min..max + Regen");
  JsonDocument st; deserializeJson(st, req("/api/status", HTTP_GET, ""));
  CHECK(st["weather"]["temp"] == 3.4f && st["weather"]["text"] == "leichter Regen" && st["weather"]["place"] == "Chemnitz", "/api/status: weather");
  // Dienst mit Quelle wx_jetzt bekommt das Icon aus dem Wert
  CHECK(ok(req("/api/services", HTTP_POST, R"({"services":[{"key":"wetter","icon":"sun","type":"text","src":"wx_jetzt"}]})")), "Dienst mit Quelle wx_jetzt");
  run(50);
  JsonDocument sv; deserializeJson(sv, req("/api/state", HTTP_GET, ""));
  std::string svs; serializeJson(sv["app"]["services"], svs); std::cout << svs << "\n";
  CHECK(sv["app"]["services"][0]["icon"] == "rain" && std::string(sv["app"]["services"][0]["label"] | "").find("leichter Regen") != std::string::npos,
        "Dienst zeigt Icon aus dem Wert (rain statt sun)");
  runLong(14 * 60000);
  CHECK(g_httpGets[wurl] == 1, "14 min: kein neuer Abruf");
  runLong(2 * 60000);
  CHECK(g_httpGets[wurl] == 2, "nach 15 min neu abgerufen");
  // Fehler
  g_http[wurl] = {500, "", "kaputt"};
  req("/api/weather", HTTP_POST, R"({"action":"refresh"})");
  run(200);
  JsonDocument ws; deserializeJson(ws, req("/api/weather", HTTP_GET, ""));
  CHECK(std::string(ws["error"] | "") == "HTTP 500" && ws["now"]["temp"] == 3.4f, "Fehler steht drin, letzte Werte bleiben");
  // anderer Ort: alte Werte weg
  g_http[U(Weather::url(48.1374f, 11.5755f))] = {200, "", WX};
  req("/api/weather", HTTP_POST, R"({"lat":48.1374,"lon":11.5755,"place":"München"})");
  run(200);
  CHECK(g_httpGets[U(Weather::url(48.1374f, 11.5755f))] == 1, "neuer Ort sofort abgerufen");

  // ================================================================ ICS lesen
  {
    struct tm t; localNow(t);
    int32_t today = IcsReader::dayOf(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday);
    CHECK(IcsReader::dayOf(1970, 1, 1) == 0 && IcsReader::dayOf(2026, 12, 8) == 20795, "Tagesnummern");
    int y, m, d; IcsReader::civil(20795, y, m, d);
    CHECK(y == 2026 && m == 12 && d == 8, "Tagesnummer -> Datum");
    CHECK(U(Waste::whenText(20795, 20795)) == "heute" && U(Waste::whenText(20796, 20795)) == "morgen" &&
          U(Waste::whenText(20797, 20795)) == "Do" && U(Waste::whenText(20805, 20795)) == "18.12.", "heute/morgen/Wochentag/Datum (8.12.2026 = Di)");
    CHECK(U(Waste::slug("Gelber Sack")) == "gelber_sack" && U(Waste::slug("Restmüll 14-tägl.")) == "restmuell_14_taegl", "Namen fuer Quellen");
    bool okd;
    CHECK(IcsReader::parseDate("20261208", okd) == 20795 && okd && IcsReader::parseDate("20261208T060000", okd) == 20795 &&
          IcsReader::parseDate("20261207T230000Z", okd) == 20795, "Datum, Ortszeit, UTC 23 Uhr = naechster Tag (MEZ)");
    auto ds = [](int32_t day) { int y, m, d; IcsReader::civil(day, y, m, d); char b[10]; snprintf(b, 10, "%04d%02d%02d", y, m, d); return std::string(b); };
    std::string ics =
      "BEGIN:VCALENDAR\r\nVERSION:2.0\r\n"
      "BEGIN:VEVENT\r\nDTSTART;VALUE=DATE:" + ds(today + 1) + "\r\nSUMMARY:Gelbe\r\n  Tonne\r\nDESCRIPTION:Bitte bis 6 Uhr\\, danke\r\nEND:VEVENT\r\n"
      "BEGIN:VEVENT\r\nDTSTART;TZID=Europe/Berlin:" + ds(today + 1) + "T070000\r\nSUMMARY:Bio\\, Papier\r\nEND:VEVENT\r\n"
      "BEGIN:VEVENT\r\nDTSTART;VALUE=DATE:" + ds(today - 30) + "\r\nSUMMARY:Restmüll\r\nRRULE:FREQ=WEEKLY;INTERVAL=2\r\nEXDATE;VALUE=DATE:" + ds(today - 30 + 42) + "\r\nEND:VEVENT\r\n"
      "BEGIN:VEVENT\r\nDTSTART;VALUE=DATE:" + ds(today + 3) + "\r\nSUMMARY:Schadstoffmobil\r\nRRULE:FREQ=DAILY;COUNT=2\r\nEND:VEVENT\r\n"
      "BEGIN:VEVENT\r\nDTSTART;VALUE=DATE:" + ds(today - 400) + "\r\nSUMMARY:Alt\r\nEND:VEVENT\r\n"
      "BEGIN:VEVENT\r\nDTSTART;VALUE=DATE:" + ds(today + 200) + "\r\nSUMMARY:Weit weg\r\nEND:VEVENT\r\n"
      "END:VCALENDAR\r\n";
    IcsReader r; r.from = today; r.until = today + 60;
    for (size_t i = 0; i < ics.size(); i += 7) r.feed(ics.data() + i, std::min<size_t>(7, ics.size() - i));   // in kleinen Stuecken
    r.finish();
    std::string lst; for (auto& p : r.out) lst += std::to_string(p.day - today) + ":" + U(p.what) + " | "; std::cout << lst << "\n";
    CHECK(r.events == 6, "6 Termine gelesen");
    CHECK(r.out.size() >= 4 && r.out[0].day == today + 1 && U(r.out[0].what) == "Gelbe Tonne" && U(r.out[1].what) == "Bio, Papier",
          "Fortsetzungszeile und \\, verstanden, sortiert");
    int rest = 0, rest12 = 0, schad = 0;
    for (auto& p : r.out) {
      if (p.what == "Restmüll") { rest++; if (p.day == today - 30 + 42) rest12++; if ((p.day - (today - 30)) % 14) rest = 100; }
      if (p.what == "Schadstoffmobil") schad++;
    }
    CHECK(rest == 3 && rest12 == 0, "Restmuell alle 2 Wochen, ein Termin per EXDATE ausgelassen");
    CHECK(schad == 2, "COUNT=2");
    bool far = false; for (auto& p : r.out) if (p.what == "Weit weg" || p.what == "Alt") far = true;
    CHECK(!far, "nur die naechsten 60 Tage");
    IcsReader f; f.from = today; f.until = today + 60; f.filter = {"gelb", "rest"};
    f.feed(ics.data(), ics.size()); f.finish();
    bool onlyF = !f.out.empty(); for (auto& p : f.out) if (p.what != "Gelbe Tonne" && p.what != "Restmüll") onlyF = false;
    CHECK(onlyF, "Filter: nur Gelb und Rest");
    IcsReader mo; mo.from = IcsReader::dayOf(2027, 1, 1); mo.until = mo.from + 400;
    std::string m31 = "BEGIN:VEVENT\nDTSTART;VALUE=DATE:20270131\nSUMMARY:M\nRRULE:FREQ=MONTHLY;UNTIL=20270801\nEND:VEVENT\n";
    mo.feed(m31.data(), m31.size()); mo.finish();
    CHECK(mo.out.size() == 4, "monatlich am 31.: nur Jan, Maer, Mai, Jul (bis 1.8.)");

    // ================================================================ Muellabfuhr
    std::string url = "https://abfall.example/kalender.ics";
    g_http[url] = {200, "", ics};
    CHECK(!ok(req("/api/waste", HTTP_POST, R"({"enabled":true})")), "ohne Link nicht einschaltbar");
    CHECK(!ok(req("/api/waste", HTTP_POST, R"({"url":"ftp://x"})")), "ftp abgelehnt");
    CHECK(ok(req("/api/waste", HTTP_POST, R"({"enabled":true,"url":"webcal://abfall.example/kalender.ics","remind":"18:00","beep":true})")), "Kalender gespeichert (webcal://)");
    run(300);
    CHECK(g_httpGets[url] == 1, "webcal:// als https:// abgerufen");
    JsonDocument wa; deserializeJson(wa, req("/api/waste", HTTP_GET, ""));
    std::string was; serializeJson(wa, was); std::cout << was.substr(0, 400) << "\n";
    CHECK(wa["next"][0]["when"] == "morgen" && wa["next"][0]["what"] == "Gelbe Tonne" && wa["error"].isNull(), "/api/waste: naechste Termine");
    std::string nx = sensorVal("muell_naechste");
    CHECK(nx.find("Gelbe Tonne+Bio, Papier morgen") != std::string::npos && nx.find("\"i\":\"trash\"") != std::string::npos, "Quelle muell_naechste");
    CHECK(sensorVal("muell_tage") == "1" && sensorVal("muell_gelbe_tonne").find("morgen") != std::string::npos &&
          sensorVal("muell_restmuell") != "<fehlt>", "muell_tage, muell_<art>");
    JsonDocument s2; deserializeJson(s2, req("/api/status", HTTP_GET, ""));
    CHECK(s2["waste"]["days"] == 1 && s2["waste"]["next"] == "Gelbe Tonne, Bio, Papier", "/api/status: waste");
    // Erinnerung: vor 18 Uhr nichts, ab 18 Uhr Prio-Text + Ton
    req("/api/cmd", HTTP_POST, R"({"prio_clear":true})");
    g_tones.clear();
    waste.tick(today, 17 * 60 + 59);
    CHECK(!waste.reminding() && app.prioTextNow() == "", "17:59: keine Erinnerung");
    req("/api/beep", HTTP_POST, R"({"on":true})");
    hw.buzzer = 2; hw.save(); beeper.begin(2, 2, 0);
    waste.tick(today, 18 * 60);
    CHECK(waste.reminding() && app.prioTextNow() == "Morgen: Gelbe Tonne, Bio, Papier", "18:00: Prio-Text \"Morgen: ...\"");
    run(500);
    CHECK(!g_tones.empty(), "Ton dazu");
    waste.tick(today, 19 * 60);
    CHECK(app.prioTextNow() == "Morgen: Gelbe Tonne, Bio, Papier", "bleibt stehen");
    JsonDocument s3; deserializeJson(s3, req("/api/status", HTTP_GET, ""));
    CHECK(s3["waste"]["reminder"] == "Morgen: Gelbe Tonne, Bio, Papier", "/api/status: Erinnerung aktiv");
    CHECK(ok(req("/api/beep", HTTP_POST, R"({"ack":true})")), "quittieren (wie Stoerung)");
    CHECK(!waste.reminding() && app.prioTextNow() == "" && g_nvs["waste/ack"] == std::to_string(today + 1), "quittiert: Prio-Text weg, gemerkt");
    waste.tick(today, 20 * 60);
    CHECK(!waste.reminding(), "kommt am selben Abend nicht wieder");
    // naechste Abfuhr: Mitternacht beendet die Erinnerung
    g_nvs["waste/ack"] = "";
    Waste w2; w2.on = true; w2.url = "x"; w2.list = {{today + 1, "Gelb"}, {today + 8, "Bio"}};
    std::string started, ended;
    w2.onRemind = [&](const String& t, bool) { started = t.c_str(); };
    w2.onRemindEnd = [&](const String& t) { ended = t.c_str(); };
    w2.tick(today, 18 * 60 + 30);
    CHECK(started == "Morgen: Gelb", "Erinnerung (eigenes Objekt)");
    w2.tick(today + 1, 0);
    CHECK(ended == "Morgen: Gelb" && !w2.reminding(), "um Mitternacht vorbei");
    // fremder Prio-Text wird nicht ueberschrieben: dann Lauftext
    req("/api/text", HTTP_POST, R"({"text":"Besuch kommt","prio":true})");
    g_nvs["waste/ack"] = "";
    Waste& W = waste;
    W.configure(JsonDocument().as<JsonVariantConst>());
    { JsonDocument a; a["action"] = "refresh"; W.configure(a.as<JsonVariantConst>()); }
    run(300);
    waste.tick(today, 18 * 60 + 1);
    CHECK(app.prioTextNow() == "Besuch kommt", "fremder Prio-Text bleibt");
    req("/api/cmd", HTTP_POST, R"({"prio_clear":true})");
    // Fehler: kein Kalender
    g_http[url] = {200, "", "<html>nix</html>"};
    req("/api/waste", HTTP_POST, R"({"action":"refresh"})");
    run(300);
    JsonDocument we; deserializeJson(we, req("/api/waste", HTTP_GET, ""));
    CHECK(std::string(we["error"] | "").find("keine Termine") != std::string::npos, "HTML statt ICS: Fehler");
    req("/api/waste", HTTP_POST, R"({"enabled":false})");
  }

  // ================================================================ Kurzzeit-Timer
  CHECK(App::parseDuration("10") == 600 && App::parseDuration("90s") == 90 && App::parseDuration("5m") == 300 && App::parseDuration("1h30m") == 5400 &&
        App::parseDuration("4:30") == 270 && App::parseDuration("1:00:00") == 3600 && App::parseDuration("2,5") == 150 &&
        App::parseDuration("x") == -1 && App::parseDuration("4:75") == -1 && App::parseDuration("") == -1, "Dauer lesen (10 = Minuten, 90s, 5m, 1h30m, 4:30)");
  CHECK(!ok(req("/api/timer", HTTP_POST, R"({"min":2000})")), "> 24 h abgelehnt");
  CHECK(ok(req("/api/timer", HTTP_POST, R"({"min":1,"name":"Tee"})")), "Timer 1 min \"Tee\"");
  run(100);
  JsonDocument t1; deserializeJson(t1, req("/api/state", HTTP_GET, ""));
  CHECK(t1["app"]["screen"] == "timer" && t1["app"]["timer"]["running"] == true && t1["app"]["timer"]["left"] == 60 && t1["app"]["timer"]["name"] == "Tee", "Anzeige: Timer laeuft, 60 s");
  std::string fr = req("/api/frame", HTTP_GET, "");
  CHECK(fr.find_first_not_of("0\n") != std::string::npos, "Bild nicht leer");
  req("/api/text", HTTP_POST, R"({"text":"Prio","prio":true})");
  run(100);
  JsonDocument t2; deserializeJson(t2, req("/api/state", HTTP_GET, ""));
  CHECK(t2["app"]["screen"] == "timer", "Timer steht vor einem Prio-Text");
  req("/api/cmd", HTTP_POST, R"({"prio_clear":true})");
  g_tones.clear();
  runLong(61000);
  JsonDocument t3; deserializeJson(t3, req("/api/timer", HTTP_GET, ""));
  CHECK(t3["ringing"] == true && t3["running"] == false && !g_tones.empty(), "nach 60 s: klingelt (Ton)");
  size_t n1 = g_tones.size();
  runLong(10000);
  CHECK(g_tones.size() > n1, "klingelt nach 10 s nochmal");
  req("/api/beep", HTTP_POST, R"({"ack":true})");
  JsonDocument t4; deserializeJson(t4, req("/api/timer", HTTP_GET, ""));
  CHECK(t4["ringing"] == false, "quittiert");
  // MQTT, GET, stop, add
  app.onMessage("cmd/timer", "90s");
  CHECK(app.timerRunning() && app.timerLeft(millis()) == 90, "MQTT cmd/timer 90s");
  CHECK(ok(req("/api/timer", HTTP_POST, R"({"add":30})")) && app.timerLeft(millis()) == 120, "+30 s");
  app.onMessage("cmd/timer", "stop");
  CHECK(!app.timerRunning() && !app.timerRinging(), "stop");
  server.argv.clear(); server.authOk = true; server.argv["start"] = "2m"; server.argv["name"] = "Ei";
  server.find("/api/timer", HTTP_GET)->fn();
  CHECK(app.timerRunning() && app.timerLeft(millis()) == 120 && server.body.find("\"name\":\"Ei\"") != std::string::npos, "GET ?start=2m&name=Ei");
  JsonDocument t5; deserializeJson(t5, req("/api/status", HTTP_GET, ""));
  CHECK(t5["timer"]["running"] == true, "/api/status: timer");
  // klingelt ohne Quittieren hoechstens 1 min
  runLong(125000);
  CHECK(app.timerRinging(), "klingelt");
  runLong(61000);
  CHECK(!app.timerRinging(), "nach 1 min von selbst aus");

  // Backup kennt die neuen Bereiche
  std::string b = req("/api/backup", HTTP_GET, "");
  CHECK(b.find("\"wx\"") != std::string::npos && b.find("\"waste\"") != std::string::npos, "Sicherung enthaelt wx und waste");

  std::cout << (fails ? "FEHLER " : "ALLES OK ") << fails << "\n";
  return fails ? 1 : 0;
}
