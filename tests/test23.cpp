// openSenseMap: Box-ID aus Link, Schluessel, Zeitstempel, Abruf, nur neue/junge Messungen, Fehler, Boxwechsel
#include "../Statusdisplay/Statusdisplay.ino"
#include "../Statusdisplay/Web.cpp"
#include "HTTPClient.h"
#include "Preferences.h"
#include <iostream>
#include <ctime>

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { fails++; std::cout << "FEHLER: " << msg << "\n"; } else std::cout << "ok: " << msg << "\n"; } while (0)

static std::string req(const char* path, HTTPMethod method, const std::string& body) {
  server.argv.clear(); server.authOk = true;
  if (body.size()) server.argv["plain"] = body;
  server.find(path, method)->fn();
  return server.body;
}
static void run(int ms) { for (int t = 0; t < ms; t += 5) { loop(); delay(3); } }
static std::string iso(time_t t) { char b[32]; strftime(b, sizeof b, "%Y-%m-%dT%H:%M:%S.123Z", gmtime(&t)); return b; }
static const char* BOX = "5e60f87357703e001be9fbaa";
static const std::string URL = std::string("https://api.opensensemap.org/boxes/") + BOX;

// Aufbau wie die echte Antwort von /boxes/<id> (gekuerzt), Werte als Text
static std::string boxJson(const std::string& temp, time_t tTemp, time_t tOld) {
  return R"({"_id":"5e60f87357703e001be9fbaa","name":"Wetterstation Testdorf","exposure":"outdoor","description":")" +
         std::string(3000, 'x') + R"(","loc":[{"geometry":{"coordinates":[12.9,50.8]}}],"sensors":[)"
         R"({"title":"Temperatur","unit":"°C","sensorType":"HDC1080","icon":"osem-thermometer","_id":"5e60f87357703e001be9fbb2","lastMeasurement":{"createdAt":")" + iso(tTemp) + R"(","value":")" + temp + R"("}},)"
         R"({"title":"rel. Luftfeuchte","unit":"%","sensorType":"HDC1080","_id":"5e60f87357703e001be9fbb1","lastMeasurement":{"createdAt":")" + iso(tTemp) + R"(","value":"73.02"}},)"
         R"({"title":"PM2.5","unit":"µg/m³","sensorType":"SDS 011","_id":"5e60f87357703e001be9fbb3","lastMeasurement":{"createdAt":")" + iso(tOld) + R"(","value":"0.20"}},)"
         R"({"title":"UV-Intensität","unit":"μW/cm²","sensorType":"VEML6070","_id":"5e60f87357703e001be9fbb4","lastMeasurement":null},)"
         R"({"title":"Temperatur","unit":"°C","sensorType":"BMP280","_id":"5e60f87357703e001be9fbb5","lastMeasurement":{"createdAt":")" + iso(tTemp) + R"(","value":"12.80"}}]})";
}
static JsonDocument state() { JsonDocument d; deserializeJson(d, req("/api/osm", HTTP_GET, "")); return d; }
static JsonObject sensorOf(JsonDocument& d, const char* key) {
  for (JsonObject s : d["sensors"].as<JsonArray>()) if (s["key"] == key) return s;
  return JsonObject();
}
static std::string svcLabel(const char* key) {
  JsonDocument d; deserializeJson(d, req("/api/state", HTTP_GET, ""));
  for (JsonObject s : d["app"]["services"].as<JsonArray>()) if (s["key"] == key) return s["label"].as<std::string>();
  return "?";
}
static int sensorAge(const char* type) {
  JsonDocument d; app.sensorJson(d.to<JsonObject>());
  for (JsonObject v : d["values"].as<JsonArray>()) if (v["type"] == type) return v["age"] | -1;
  return -2;
}

int main() {
  // --- Hilfsfunktionen
  CHECK(Osm::boxFromInput("https://opensensemap.org/explore/5e60f87357703e001be9fbaa") == BOX, "ID aus Karten-Link");
  CHECK(Osm::boxFromInput("https://api.opensensemap.org/boxes/5E60F87357703E001BE9FBAA/sensors") == BOX, "ID aus API-Link, Grossbuchstaben");
  CHECK(Osm::boxFromInput(" 5e60f87357703e001be9fbaa ") == BOX, "nur die ID");
  CHECK(Osm::boxFromInput("https://opensensemap.org/explore/5e60f873") == "" &&
        Osm::boxFromInput("5e60f87357703e001be9fbaa1") == "", "zu kurz / zu lang -> keine ID");
  CHECK(Osm::keyFor("Temperatur") == "osm_temperatur" && Osm::keyFor("rel. Luftfeuchte") == "osm_rel_luftfeuchte" &&
        Osm::keyFor("PM2.5") == "osm_pm2_5" && Osm::keyFor("UV-Intensität") == "osm_uv_intensitaet" &&
        Osm::keyFor("Beleuchtungsstärke") == "osm_beleuchtungsstaerke" && Osm::keyFor("  ") == "osm_wert",
        "Schluessel aus Titeln (Umlaute, Satzzeichen)");
  CHECK(Osm::keyFor("Ein sehr langer Sensorname mit vielen Woertern").length() <= 28, "Schluessel hoechstens 28 Zeichen");
  CHECK(Osm::parseIso("2026-11-13T09:54:30.065Z") == 1794563670u && Osm::parseIso("2024-02-29T00:00:00Z") == 1709164800u &&
        Osm::parseIso("Quatsch") == 0, "ISO-Zeitstempel (UTC, Schaltjahr)");

  // --- Geraet
  WiFiClient::inbox = std::string("\x20\x02\x00\x00", 4);
  g_nvs["net/ssid"] = "Lowies Bude";
  setup();
  run(300);
  app.onMessage("cmd/services", R"([{"key":"aussen","icon":"thermo","type":"text","unit":"°C","src":"osm_temperatur","timeout":3600}])");
  time_t now = time(nullptr);
  g_http[URL] = {200, "", boxJson("13.02", now - 120, now - 3 * 3600)};

  std::string r = req("/api/osm", HTTP_POST, R"({"enabled":true})");
  CHECK(r.find("erst eine Box") != std::string::npos, "einschalten ohne Box abgelehnt");
  r = req("/api/osm", HTTP_POST, R"({"box":"https://opensensemap.org/explore/kaputt"})");
  CHECK(r.find("keine Box-ID") != std::string::npos, "Link ohne ID abgelehnt");
  r = req("/api/osm", HTTP_POST, R"({"enabled":true,"box":"https://opensensemap.org/explore/5e60f87357703e001be9fbaa","interval":5,"max_age":60})");
  std::cout << r << "\n";
  CHECK(g_nvs["osm/box"] == BOX && g_nvs["osm/on"] == "1", "Box und Schalter im Flash");
  run(300);
  JsonDocument s = state();
  std::cout << req("/api/osm", HTTP_GET, "") << "\n";
  CHECK(s["name"] == "Wetterstation Testdorf" && s["exposure"] == "outdoor" && s["sensors"].size() == 5 && s["error"].isNull(),
        "Box abgerufen: Name, draussen, 5 Sensoren");
  JsonObject t = sensorOf(s, "osm_temperatur");
  CHECK(t["value"] == "13.02" && t["unit"] == "°C" && (t["age"] | 0) >= 119 && (t["age"] | 0) < 200, "Temperatur mit Alter der Messung");
  CHECK(!sensorOf(s, "osm_temperatur_2").isNull() && sensorOf(s, "osm_temperatur_2")["value"] == "12.80", "zweite Temperatur bekommt _2");
  CHECK(sensorOf(s, "osm_pm2_5")["old"] == true, "3 h alte Messung als zu alt markiert");
  CHECK(sensorOf(s, "osm_uv_intensitaet")["value"] == "", "Sensor ohne Messung");
  CHECK(svcLabel("aussen").find("13.0") != std::string::npos, "Dienst mit Quelle osm_temperatur zeigt den Wert");
  int age = sensorAge("osm_temperatur");
  CHECK(age >= 119 && age < 200, "Sensorliste: Alter = Alter der Messung");
  CHECK(sensorAge("osm_pm2_5") == -2, "zu alte Messung nicht uebernommen");
  CHECK(sensorAge("osm_uv_intensitaet") == -2, "Sensor ohne Messung nicht uebernommen");
  JsonDocument sj; app.sensorJson(sj.to<JsonObject>());
  bool lab = false;
  for (JsonObject v : sj["values"].as<JsonArray>()) if (v["type"] == "osm_rel_luftfeuchte" && v["label"] == "openSenseMap – rel. Luftfeuchte %") lab = true;
  CHECK(lab, "Bedeutung fuer den Dienste-Editor");

  // gleiche Messung nochmal: nicht erneut uebernommen (sonst wuerde ein Dienst nie veralten)
  app.onMessage("svc/aussen", "99");                  // Dienst zwischendurch anders gesetzt
  req("/api/osm", HTTP_POST, R"({"action":"refresh"})");
  run(300);
  CHECK(svcLabel("aussen").find("99") != std::string::npos, "unveraenderte Messung wird nicht erneut gesendet");
  // neue Messung
  now = time(nullptr);
  g_http[URL] = {200, "", boxJson("-2.5", now - 10, now - 3 * 3600)};
  req("/api/osm", HTTP_POST, R"({"action":"refresh"})");
  run(300);
  CHECK(svcLabel("aussen").find("-2.5") != std::string::npos, "neue Messung kommt im Dienst an");
  // max. Alter egal -> auch die alte PM2.5-Messung
  req("/api/osm", HTTP_POST, R"({"max_age":0})");
  req("/api/osm", HTTP_POST, R"({"action":"refresh"})");
  run(300);
  CHECK(sensorAge("osm_pm2_5") > 3 * 3600 - 10, "max. Alter 0: auch alte Messung uebernommen");

  // Fehler
  g_http[URL] = {404, "", R"({"code":"NotFound","message":"Box not found"})"};
  req("/api/osm", HTTP_POST, R"({"action":"refresh"})");
  run(300);
  s = state();
  CHECK(s["error"] == "Box nicht gefunden (ID pruefen)" && s["sensors"].size() == 5, "404: Meldung, alte Werte bleiben stehen");
  g_http[URL] = {200, "", "<html>Wartung</html>"};
  req("/api/osm", HTTP_POST, R"({"action":"refresh"})");
  run(300);
  CHECK(state()["error"] == "Antwort ist kein JSON", "kein JSON");
  g_http[URL] = {200, "", R"({"message":"Rate limit"})"};
  req("/api/osm", HTTP_POST, R"({"action":"refresh"})");
  run(300);
  CHECK(state()["error"] == "openSenseMap: Rate limit", "Meldung der API wird angezeigt");
  g_http.erase(URL);
  req("/api/osm", HTTP_POST, R"({"action":"refresh"})");
  run(300);
  CHECK(state()["error"].as<std::string>().size() > 0 && svcLabel("aussen").find("-2.5") != std::string::npos, "nicht erreichbar: Dienst behaelt letzten Wert");

  // andere Box: alte osm_-Werte weg, ausser der als Quelle genutzte
  std::string box2 = "0123456789abcdef01234567";
  g_http[std::string("https://api.opensensemap.org/boxes/") + box2] = {200, "", R"({"name":"Zweite","sensors":[]})"};
  req("/api/osm", HTTP_POST, (R"({"box":")" + box2 + R"("})").c_str());
  run(300);
  CHECK(sensorAge("osm_rel_luftfeuchte") == -2 && sensorAge("osm_temperatur") != -2, "Boxwechsel: ungenutzte Werte vergessen, genutzter bleibt");
  CHECK(state()["name"] == "Zweite" && state()["sensors"].size() == 0, "neue Box abgerufen");

  // Intervall: ohne refresh erst nach Ablauf wieder abrufen
  g_http[std::string("https://api.opensensemap.org/boxes/") + box2] = {200, "", R"({"name":"Zweite neu","sensors":[]})"};
  run(500);
  CHECK(state()["name"] == "Zweite", "innerhalb des Intervalls kein neuer Abruf");
  r = req("/api/osm", HTTP_POST, R"({"interval":1})");
  CHECK(r.find("2-120") != std::string::npos, "Intervall unter 2 min abgelehnt");
  req("/api/osm", HTTP_POST, R"({"enabled":false})");
  r = req("/api/osm", HTTP_POST, R"({"action":"refresh"})");
  CHECK(r.find("einschalten") != std::string::npos, "ausgeschaltet: kein Abruf");

  std::cout << (fails ? "FEHLER " : "ALLES OK ") << fails << "\n";
  return fails ? 1 : 0;
}
