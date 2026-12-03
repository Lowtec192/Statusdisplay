// Sensor-Test: BME280/BMP280 (Datenblatt-Beispiel), BME680, Werte im Verbund, Geruchsalarm, Hardware-API
#include "../Statusdisplay/Statusdisplay.ino"
#include "../Statusdisplay/Web.cpp"
#include "Wire.h"
#include "Preferences.h"
#include "HTTPClient.h"
#include "esp_now.h"
#include <iostream>
#include <fstream>
#include <cmath>

std::string screenAscii();
static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { fails++; std::cout << "FEHLER: " << msg << "\n"; } else std::cout << "ok: " << msg << "\n"; } while (0)
static const uint8_t MMAC[6] = {0x24, 0x58, 0x7C, 0xA1, 0xB2, 0xC3};
static const uint8_t SMAC[6] = {0x24, 0x58, 0x7C, 0x11, 0x22, 0x33};
static Link sl;

static std::string req(const char* path, HTTPMethod method, const std::string& body, const std::map<std::string, std::string>& args = {}) {
  server.argv.clear(); server.authOk = true;
  if (body.size()) server.argv["plain"] = body;
  for (auto& kv : args) server.argv[kv.first] = kv.second;
  server.find(path, method)->fn();
  return server.body;
}
static void deliver() {
  for (auto& p : g_air) {
    bool bc = memcmp(p.to, "\xFF\xFF\xFF\xFF\xFF\xFF", 6) == 0;
    if (memcmp(p.from, MMAC, 6) != 0 && (bc || memcmp(p.to, MMAC, 6) == 0)) verbund.rx(p.from, p.data.data(), p.data.size(), -50);
    if (memcmp(p.from, SMAC, 6) != 0 && (bc || memcmp(p.to, SMAC, 6) == 0)) sl.rx(p.from, p.data.data(), p.data.size(), -60);
  }
  g_air.clear();
}
static void run(int ms) {
  for (int t = 0; t < ms; t += 5) {
    loop(); deliver();
    memcpy(g_nowSelf, SMAC, 6); sl.loop(millis()); memcpy(g_nowSelf, MMAC, 6);
    deliver(); delay(3);
  }
}
static void put16(I2CDev& d, int reg, int v) { d.regs[reg] = v & 0xFF; d.regs[reg + 1] = (v >> 8) & 0xFF; }

// BMP280-Datenblatt, Kap. 8.2: adc_T=519888, adc_P=415148 -> 25,08 Grad / 100653,27 Pa
static void setupBme280(uint8_t addr, uint8_t id) {
  I2CDev d;
  d.regs[0xD0] = id;
  int c[] = {27504, 26435, -1000, 36477, -10685, 3024, 2855, 140, -7, 15500, -14600, 6000};
  for (int i = 0; i < 12; i++) put16(d, 0x88 + i * 2, c[i]);
  d.regs[0xA1] = 75;                                 // H1
  put16(d, 0xE1, 362); d.regs[0xE3] = 0;             // H2, H3
  d.regs[0xE4] = 0x14; d.regs[0xE5] = 0x04; d.regs[0xE6] = 0x00; d.regs[0xE7] = 30;   // H4=324, H5=0, H6
  uint32_t aP = 415148, aT = 519888;
  d.regs[0xF7] = aP >> 12; d.regs[0xF8] = (aP >> 4) & 0xFF; d.regs[0xF9] = (aP & 0xF) << 4;
  d.regs[0xFA] = aT >> 12; d.regs[0xFB] = (aT >> 4) & 0xFF; d.regs[0xFC] = (aT & 0xF) << 4;
  d.regs[0xFD] = 0x6E; d.regs[0xFE] = 0x00;          // adc_H 28160
  g_i2c[addr] = d;
}
// BME680 mit typischen Kalibrierwerten
static void setupBme680(uint8_t addr, uint16_t gasAdc, uint8_t range) {
  I2CDev d;
  d.regs[0xD0] = 0x61; d.regs[0xF0] = 0;
  put16(d, 0xE9, 26015); put16(d, 0x8A, 26371); d.regs[0x8C] = 3;            // T1..T3
  put16(d, 0x8E, 37225); put16(d, 0x90, -10391); d.regs[0x92] = 88;           // P1..P3
  put16(d, 0x94, 6744); put16(d, 0x96, -131); d.regs[0x99] = 30; d.regs[0x98] = 23;
  put16(d, 0x9C, -2620); put16(d, 0x9E, -3220); d.regs[0xA0] = 30;
  // H1 = 716 = 0x2CC: E3=0x2C, E2 low=0xC; H2 = 1010 = 0x3F2: E1=0x3F, E2 high=0x2
  d.regs[0xE3] = 0x2C; d.regs[0xE2] = 0x2C; d.regs[0xE1] = 0x3F;
  d.regs[0xE4] = 0; d.regs[0xE5] = 45; d.regs[0xE6] = 20; d.regs[0xE7] = 120; d.regs[0xE8] = (uint8_t)-100;
  d.regs[0xED] = (uint8_t)-30; put16(d, 0xEB, -10000); d.regs[0xEE] = 18;     // G1..G3
  d.regs[0x00] = 40; d.regs[0x02] = 0x10; d.regs[0x04] = 0x00;
  uint32_t aP = 330000, aT = 500000;
  d.regs[0x1D] = 0x80;
  d.regs[0x1F] = aP >> 12; d.regs[0x20] = (aP >> 4) & 0xFF; d.regs[0x21] = (aP & 0xF) << 4;
  d.regs[0x22] = aT >> 12; d.regs[0x23] = (aT >> 4) & 0xFF; d.regs[0x24] = (aT & 0xF) << 4;
  d.regs[0x25] = 0x5A; d.regs[0x26] = 0x00;
  d.regs[0x2A] = gasAdc >> 2; d.regs[0x2B] = ((gasAdc & 3) << 6) | 0x30 | range;
  g_i2c[addr] = d;
}

// Quelltext der Oberflaeche (web/), fuer Inhaltspruefungen
static std::string webFile(const char* name) {
  std::string dir = __FILE__;
  dir = dir.substr(0, dir.find_last_of('/') + 1);
  std::ifstream f(dir + "../web/" + name, std::ios::binary);
  return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
}

int main() {
  WiFiClient::inbox = std::string("\x20\x02\x00\x00", 4);
  g_nvs["net/ssid"] = "Lowies Bude";
  g_nvs["link/role"] = "1";
  memcpy(g_nowSelf, MMAC, 6);
  setupBme280(0x76, 0x60);
  setup();
  run(200);
  CHECK(env.chip() == CHIP_BME280 && env.address() == 0x76, "BME280 an 0x76 erkannt");
  run(500);
  const EnvReading& r = env.last();
  printf("BME280: %.2f Grad, %.2f hPa, %.1f %%\n", r.t, r.p, r.h);
  CHECK(fabs(r.t - 25.08) < 0.01 && fabs(r.p - 1006.5327) < 0.01, "Datenblatt-Beispiel: 25,08 Grad / 1006,53 hPa");
  CHECK(r.hasH && r.h > 0 && r.h < 100, "Feuchte plausibel");
  CHECK(g_i2c[0x76].regs[0xF2] == 0x01 && (g_i2c[0x76].regs[0xF4] & 3) == 1, "BME280: Feuchte-Oversampling + forced mode");
  std::string sj = req("/api/sensor", HTTP_GET, "");
  CHECK(sj.find("\"type\":\"A1B2C3_temp\",\"value\":\"25.1\"") != std::string::npos && sj.find("Master – Temperatur") != std::string::npos,
        "Wert A1B2C3_temp als Quelle mit Beschriftung");
  CHECK(WiFiClient::outbox.find("statusdisplay/sensor/A1B2C3") != std::string::npos, "MQTT sensor/A1B2C3");
  std::cout << "GET /api/rack: " << req("/api/rack", HTTP_GET, "") << "\n";

  // BMP280 (ohne Feuchte)
  {
    g_i2c.clear(); setupBme280(0x77, 0x58);
    EnvSensor e2; e2.begin(22, 23);
    for (int i = 0; i < 10; i++) { e2.loop(millis()); delay(10); }
    CHECK(e2.chip() == CHIP_BMP280 && e2.last().hasT && !e2.last().hasH, "BMP280 an 0x77: ohne Feuchte");
  }
  // BME680
  {
    g_i2c.clear(); setupBme680(0x77, 400, 4);
    EnvSensor e3; e3.begin(22, 23);
    for (int i = 0; i < 60; i++) { e3.loop(millis()); delay(10); }
    const EnvReading& b = e3.last();
    printf("BME680: %.2f Grad, %.2f hPa, %.1f %%, Gas %.0f Ohm\n", b.t, b.p, b.h, b.g);
    CHECK(e3.chip() == CHIP_BME680 && b.hasG && b.t > 15 && b.t < 40 && b.p > 300 && b.p < 1200 && b.g > 10000 && b.g < 2e6, "BME680 plausibel inkl. Gas");
    CHECK(g_i2c[0x77].regs[0x71] == 0x10 && g_i2c[0x77].regs[0x64] == 0x65 && g_i2c[0x77].regs[0x5A] > 0, "BME680: Heizung 320 Grad/150 ms gesetzt");
    g_i2c[0x77].regs[0xF0] = 1;  // BME688
    EnvSensor e4; e4.begin(22, 23);
    for (int i = 0; i < 60; i++) { e4.loop(millis()); delay(10); }
    CHECK(e4.chip() == CHIP_BME688 && g_i2c[0x77].regs[0x71] == 0x20, "BME688 erkannt (andere Gasmessung)");
  }
  // Sensor ab-/angesteckt
  g_i2c.clear();
  run(45000);
  CHECK(env.chip() == CHIP_NONE, "Sensor weg -> nicht mehr erkannt");
  setupBme280(0x76, 0x60);
  run(31000);
  CHECK(env.chip() == CHIP_BME280, "wieder angesteckt -> nach 30 s erkannt");

  // Slave mit Sensor -> Werte beim Master
  sl.role = ROLE_SLAVE; sl.setMac(SMAC); memcpy(g_nowSelf, SMAC, 6); sl.begin(12); memcpy(g_nowSelf, MMAC, 6);
  run(2500);
  req("/api/link", HTTP_POST, R"({"action":"add","serial":"112233","name":"Oben"})");
  run(3000);
  CHECK(sl.master == "A1B2C3", "Slave gekoppelt");
  EnvReading sr; sr.chip = CHIP_BME680; sr.hasT = sr.hasH = sr.hasP = sr.hasG = true; sr.t = 31.4; sr.h = 40; sr.p = 990; sr.g = 120000;
  memcpy(g_nowSelf, SMAC, 6); sl.sendSensor(sr); memcpy(g_nowSelf, MMAC, 6);
  run(50);
  sj = req("/api/sensor", HTTP_GET, "");
  CHECK(sj.find("\"type\":\"112233_temp\",\"value\":\"31.4\"") != std::string::npos && sj.find("Oben – Gas") != std::string::npos, "Slave-Werte beim Master (112233_temp, Oben – Gas)");
  // Dienst mit Quelle 112233_temp
  std::cout << req("/api/services", HTTP_POST, R"({"services":[{"key":"rack","icon":"therm","type":"text","page":1,"src":"112233_temp"}]})").substr(0, 60) << "\n";
  memcpy(g_nowSelf, SMAC, 6); sl.sendSensor(sr); memcpy(g_nowSelf, MMAC, 6);
  run(50);
  std::string sv = req("/api/svc", HTTP_GET, "");
  std::cout << "GET /api/svc: " << sv.substr(0, 200) << "\n";
  CHECK(sv.find("31.4") != std::string::npos, "Dienst zeigt den Rack-Wert");

  // Geruchsalarm: 11 min sauber, dann starker Abfall
  auto feed = [&](float g, int n) {
    for (int i = 0; i < n; i++) { sr.g = g; memcpy(g_nowSelf, SMAC, 6); sl.sendSensor(sr); memcpy(g_nowSelf, MMAC, 6); run(30); g_millis += 10000;
      WiFiClient::inbox = std::string("\x20\x02\x00\x00", 4); }
  };
  feed(120000, 30);
  feed(50000, 3);
  JsonDocument st; deserializeJson(st, req("/api/state", HTTP_GET, ""));
  CHECK(!st["app"]["alarm"].is<const char*>(), "kein Alarm in der Einlaufzeit (10 min)");
  feed(120000, 40);
  feed(110000, 5);                                     // leichte Drift: kein Alarm
  deserializeJson(st, req("/api/state", HTTP_GET, ""));
  CHECK(!st["app"]["alarm"].is<const char*>(), "leichte Drift -> kein Alarm");
  feed(45000, 2);
  run(300);
  deserializeJson(st, req("/api/state", HTTP_GET, ""));
  std::cout << "Alarm: " << (st["app"]["alarm"] | "-") << "\n" << screenAscii();
  CHECK(std::string(st["app"]["alarm"] | "") == "Geruch im Rack: Oben!", "Geruchsalarm 'Geruch im Rack: Oben!'");
  CHECK(WiFiClient::outbox.find("statusdisplay/alarm") != std::string::npos, "MQTT alarm");
  std::cout << "GET /api/rack: " << req("/api/rack", HTTP_GET, "") << "\n";
  feed(115000, 3);
  deserializeJson(st, req("/api/state", HTTP_GET, ""));
  CHECK(!st["app"]["alarm"].is<const char*>(), "Luft wieder sauber -> Alarm aus");
  // Alarm abschaltbar
  std::cout << req("/api/rack", HTTP_POST, R"({"alarm_on":false,"drop":50})") << "\n";
  feed(30000, 3);
  deserializeJson(st, req("/api/state", HTTP_GET, ""));
  CHECK(!st["app"]["alarm"].is<const char*>(), "Alarm ausgeschaltet -> keine Meldung");
  std::cout << req("/api/rack", HTTP_POST, R"({"drop":5})") << "\n";

  // Hardware-API
  std::cout << "GET /api/hw: " << req("/api/hw", HTTP_GET, "") << "\n";
  std::cout << req("/api/hw", HTTP_POST, R"({"action":"test","sec":5,"rotate":180})") << "\n";
  run(300);
  std::cout << "Testbild:\n" << screenAscii();
  CHECK(g_testUntil != 0, "Testbild laeuft");
  run(5200);
  CHECK(g_testUntil == 0, "Testbild endet");
  std::cout << req("/api/hw", HTTP_POST, R"({"action":"save","sck":3})") << "\n";
  std::cout << req("/api/hw", HTTP_POST, R"({"action":"save","sda":19})") << "\n";
  std::cout << req("/api/hw", HTTP_POST, R"({"action":"save","modules":30})") << "\n";
  std::string hr = req("/api/hw", HTTP_POST, R"({"action":"save","rotate":180,"mirror":true})");
  std::cout << hr << "\n";
  CHECK(hr.find("\"ok\":true") != std::string::npos && hr.find("Neustart") == std::string::npos && g_nvs["hw/rot"] == "180", "Ausrichtung ohne Neustart gespeichert");
  hr = req("/api/hw", HTTP_POST, R"({"action":"save","led":"blau"})");
  CHECK(hr.find("LED-Farbe") != std::string::npos, "LED-Farbe 'blau' abgelehnt (Kuerzel b)");
  hr = req("/api/hw", HTTP_POST, R"({"action":"save","led":"b"})");
  CHECK(hr.find("\"ok\":true") != std::string::npos && hr.find("Neustart") == std::string::npos, "LED-Farbe ohne Neustart gespeichert");
  { std::string f = req("/api/frame", HTTP_GET, ""); CHECK(f.back() == 'b', "Vorschau des eigenen Displays blau"); }
  // ---- Automatisch speichern aus der Web-UI ("restart":false): nichts startet von selbst neu
  {
    ESP.restarted = false;
    std::string r = req("/api/hw", HTTP_POST, R"({"action":"save","modules":10,"restart":false})");
    std::cout << r << "\n";
    CHECK(r.find("\"restart\":true") != std::string::npos && r.find("\"pending\":\"Hardware\"") != std::string::npos, "Modulzahl: gespeichert, Neustart vorgemerkt");
    r = req("/api/hw", HTTP_POST, R"({"action":"save","rotate":0,"restart":false})");
    CHECK(r.find("\"restart\":false") != std::string::npos, "Drehung: wirkt sofort");
    r = req("/api/settings", HTTP_POST, R"({"mqtt_host":"10.9.8.7","mqtt_base":"rack2","restart":false})");
    std::cout << r << "\n";
    CHECK(r.find("\"restart\":false") != std::string::npos && settings.mqttHost == "10.9.8.7", "MQTT: gespeichert, ohne Neustart");
    WiFiClient::outbox.clear();
    WiFiClient::inbox = std::string("\x20\x02\x00\x00", 4);
    run(3000);
    std::cout << "MQTT-Server: " << WiFiClient::lastHost << ", Abo rack2: " << (WiFiClient::outbox.find("rack2/svc/+") != std::string::npos) << "\n";
    CHECK(WiFiClient::lastHost == "10.9.8.7" && WiFiClient::outbox.find("rack2/svc/+") != std::string::npos, "MQTT verbindet sich sofort mit dem neuen Server und Praefix");
    r = req("/api/settings", HTTP_POST, R"({"ssid":"NeuesNetz","pass":"kurz","restart":false})");
    CHECK(r.find("8-63") != std::string::npos && settings.ssid != "NeuesNetz", "WLAN: zu kurzes Passwort abgelehnt, nichts gespeichert");
    r = req("/api/settings", HTTP_POST, R"({"ssid":"NeuesNetz","restart":false})");
    CHECK(r.find("\"restart\":true") != std::string::npos && r.find("Hardware, WLAN") != std::string::npos, "WLAN: gespeichert, Neustart vorgemerkt");
    // OTA (Upload aus der Arduino IDE): an/aus und Passwort ohne Neustart
    CHECK(MDNS.up && !ArduinoOTA.mdns && ArduinoOTA.running && MDNS.arduino >= 0, "Start: mDNS selbst gestartet, OTA an und angekuendigt");
    r = req("/api/auth", HTTP_POST, R"({"ota_pass":"abc12345","restart":false})");
    CHECK(r.find("\"restart\":false") != std::string::npos && ArduinoOTA.pw == "abc12345" && MDNS.arduino == 1, "OTA-Passwort: wirkt sofort, IDE sieht 'mit Passwort'");
    r = req("/api/auth", HTTP_POST, R"({"ota_on":false,"restart":false})");
    int h0 = ArduinoOTA.handled; run(200);
    CHECK(!ArduinoOTA.running && MDNS.arduino == -1 && ArduinoOTA.handled == h0 && MDNS.up && g_nvs["auth/ota_on"] == "0", "OTA aus: Port weg, mDNS (Web-UI) bleibt");
    r = req("/api/auth", HTTP_POST, R"({"ota_on":true,"restart":false})");
    CHECK(ArduinoOTA.running && MDNS.arduino == 1, "OTA wieder an");
    CHECK(req("/api/auth", HTTP_GET, "").find("\"ota_on\":true") != std::string::npos, "GET /api/auth meldet ota_on");
    r = req("/api/auth", HTTP_POST, R"({"ota_clear":true,"restart":false})");
    CHECK(r.find("\"restart\":true") != std::string::npos, "OTA ohne Passwort: wirkt nach Neustart");
    std::string g = req("/api/settings", HTTP_GET, "");
    CHECK(g.find("\"restart_pending\":\"Hardware, WLAN, OTA-Passwort\"") != std::string::npos, "Einstellungsseite sieht, was nach dem Neustart wirkt");
    run(2000);
    CHECK(!ESP.restarted, "kein automatischer Neustart");
    req("/api/settings", HTTP_POST, R"({"mqtt_base":"statusdisplay","restart":false})");
    WiFiClient::inbox = std::string("\x20\x02\x00\x00", 4);   // MQTT verbindet sich neu
    run(500);
  }
  hr = req("/api/hw", HTTP_POST, R"({"action":"save","modules":8})");
  CHECK(hr.find("Neustart") != std::string::npos && g_nvs["hw/mods"] == "8", "Modulzahl -> Neustart");
  // nach "Neustart": Display mit 8 Modulen
  hw.load();
  disp.configure(hw.modules, hw.sck, hw.mosi, hw.cs, hw.rotate, hw.mirror, hw.reverse);
  CHECK(disp.W == 64, "Display neu konfiguriert: 64 px");
  // ---- /api/status fuer den ioBroker-Adapter
  {
    std::string st = req("/api/status", HTTP_GET, "");
    std::cout << "/api/status: " << st << "\n";
    CHECK(st.find("\"sensors\":[{") != std::string::npos && st.find("\"temp\":") != std::string::npos && st.find("\"chip\":\"BME") != std::string::npos,
          "/api/status: Rack-Sensoren mit Temperatur und Chip");
    CHECK(st.find("\"services\":[{\"key\":") != std::string::npos && st.find("\"faults\":[") != std::string::npos && st.find("\"mode\":") != std::string::npos,
          "/api/status: Dienste, Stoerungen, Modus");
    CHECK(MDNS.txt.find("device=statusdisplay") != std::string::npos, "mDNS meldet device=statusdisplay (Suche im Adapter)");
    CHECK(MDNS.txt.find("version=" FW_VERSION) != std::string::npos && st.find("\"device\":\"statusdisplay\",\"version\":\"" FW_VERSION "\"") != std::string::npos,
          "/api/status + mDNS nennen die Firmware-Version");
  }
  // ---- Zeitplan: gerade greifende Regel fuer die Markierung
  {
    std::string sj = req("/api/schedule", HTTP_GET, "");
    CHECK(sj.find("\"active\":") != std::string::npos && sj.find("\"active_off\":") != std::string::npos, "GET /api/schedule meldet die aktive Regel");
  }
  // ---- Oberflaeche: Hintergrundbild
  {
    std::string u = req("/api/ui", HTTP_GET, "");
    CHECK(u.find("\"bg\":false") != std::string::npos && u.find("\"change\":60") != std::string::npos, "Hintergrundbild ab Werk aus, Wechsel stuendlich");
    std::string r = req("/api/ui", HTTP_POST, R"({"blur":11})");
    CHECK(server.code == 400, "Unschaerfe 11 abgelehnt");
    r = req("/api/ui", HTTP_POST, R"({"bg":true,"blur":5,"gray":true,"change":0})");
    CHECK(r.find("\"ok\":true") != std::string::npos && g_nvs["ui/bg"] == "1" && g_nvs["ui/blur"] == "5", "Hintergrund gespeichert (Bereich ui)");
    settings.uiBg = false; settings.load();
    CHECK(settings.uiBg && settings.uiGray && settings.uiChange == 0, "... und nach Neustart wieder da");
    r = req("/api/ui", HTTP_POST, R"({"trans":101})");
    CHECK(server.code == 400, "Transparenz 101 abgelehnt");
    r = req("/api/ui", HTTP_POST, R"({"trans":70})");
    CHECK(req("/api/ui", HTTP_GET, "").find("\"trans\":70") != std::string::npos && g_nvs["ui/tr"] == "70", "Transparenz gespeichert");
    r = req("/api/ui", HTTP_POST, R"({"pin":"ab/../x"})");
    CHECK(server.code == 400, "Bild-Kennung mit Sonderzeichen abgelehnt");
    r = req("/api/ui", HTTP_POST, R"({"pin":"sd498813"})");
    CHECK(req("/api/ui", HTTP_GET, "").find("\"pin\":\"sd498813\"") != std::string::npos && g_nvs["ui/pin"] == "sd498813", "festes Bild gespeichert");
    req("/api/ui", HTTP_POST, R"({"pin":""})");
    CHECK(settings.uiPin == "", "festes Bild wieder freigegeben");
    std::string js = req("/app.js", HTTP_GET, "");
    CHECK(server.ctype == "application/javascript" && server.hdrs["Content-Encoding"] == "gzip" &&
          js.size() == sizeof(APP_JS_GZ) && (uint8_t)js[0] == 0x1f && (uint8_t)js[1] == 0x8b, "/app.js kommt gzip-gepackt");
    CHECK(webFile("app.js").find("picsum.photos") != std::string::npos, "app.js enthaelt das Seitenskript");
    CHECK(webFile("settings.html").find("src=\"/app.js\"") != std::string::npos && webFile("index.html").find("src=\"/app.js\"") != std::string::npos &&
          webFile("values.html").find("src=\"/app.js\"") != std::string::npos, "alle drei Seiten binden /app.js ein");
    server.hdrs.clear();
    std::string page = req("/settings", HTTP_GET, "");
    CHECK(server.ctype == "text/html; charset=utf-8" && server.hdrs["Content-Encoding"] == "gzip" && page.size() == sizeof(SETTINGS_HTML_GZ) &&
          page.size() < webFile("settings.html").size() / 2, "Einstellungsseite gzip, weniger als halb so gross");
  }
  // ---- Zugang
  std::cout << "GET /api/auth: " << req("/api/auth", HTTP_GET, "") << "\n";
  std::cout << req("/api/auth", HTTP_POST, R"({"enabled":true,"user":"lowtec","pass":"ab"})") << "\n";
  std::cout << req("/api/auth", HTTP_POST, R"({"enabled":true,"user":"a:b","pass":"geheim123"})") << "\n";
  std::string ar = req("/api/auth", HTTP_POST, R"({"enabled":true,"user":"lowtec","pass":"geheim123"})");
  std::cout << ar << "\n";
  server.argv.clear(); server.authOk = false; server.find("/api/state", HTTP_GET)->fn();
  CHECK(server.code == 401 && server.authUser == "lowtec" && server.authPass == "geheim123", "neue Zugangsdaten werden verlangt");
  CHECK(net.apPass() == "geheim123", "Setup-Hotspot nimmt das neue Passwort (>= 8 Zeichen)");
  req("/api/auth", HTTP_POST, R"({"enabled":false})");
  server.argv.clear(); server.authOk = false; server.code = 0; server.find("/api/state", HTTP_GET)->fn();
  CHECK(server.code == 200, "Anmeldung aus -> ohne Login erreichbar");
  CHECK(g_nvs["auth/on"] == "0" && g_nvs["auth/user"] == "lowtec", "Zugang im Flash (Bereich auth)");
  ar = req("/api/auth", HTTP_POST, R"({"ota_pass":"neu12345"})");
  CHECK(ar.find("Neustart") != std::string::npos && settings.otaPass == "neu12345", "IDE-Passwort geaendert -> Neustart");
  req("/api/settings", HTTP_POST, R"({"reset":true})");
  CHECK(settings.webUser == "lowtec" && !settings.webAuth, "'WLAN & MQTT zuruecksetzen' laesst den Zugang in Ruhe");
  // BOOT-Taste 5 s
  g_bootPin = 0; run(3000);
  CHECK(settings.webUser == "lowtec", "BOOT kurz: nichts passiert");
  run(3000); g_bootPin = 1; run(100);
  CHECK(settings.webUser == "admin" && settings.webPass == "statusdisplay" && settings.webAuth && g_nvs["auth/user"] == "admin", "BOOT 5 s: Zugang wie config.h");
  std::cout << (fails ? "FEHLER: " : "ALLES OK ") << fails << "\n";
  return fails ? 1 : 0;
}
