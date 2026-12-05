// Beeper-Test: Toene, Stoerungen, Wiederholen, Quittieren, nachts stumm, Slaves
#include "../Statusdisplay/Statusdisplay.ino"
#include "../Statusdisplay/Web.cpp"
#include "Wire.h"
#include "Preferences.h"
#include "HTTPClient.h"
#include "esp_now.h"
#include <iostream>
#include <cmath>
#include <sys/resource.h>
#include <sys/socket.h>
#include <unistd.h>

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


static int tonesWith(uint32_t f, size_t from = 0) { int n = 0; for (size_t i = from; i < g_tones.size(); i++) if (g_tones[i].f == f) n++; return n; }
static std::vector<uint8_t> slaveBeeps;
static std::string slaveMel;

int main() {
  WiFiClient::inbox = std::string("\x20\x02\x00\x00", 4);
  g_nvs["net/ssid"] = "Lowies Bude";
  g_nvs["link/role"] = "1";
  g_nvs["hw/buz"] = "2";
  memcpy(g_nowSelf, MMAC, 6);
  setup();
  run(300);
  CHECK(beeper.present(), "Summer an GPIO 2");
  std::cout << "GET /api/beep: " << req("/api/beep", HTTP_GET, "") << "\n";
  // Testton
  g_tones.clear();
  std::cout << req("/api/beep", HTTP_POST, R"({"play":"fehler"})") << "\n";
  run(600);
  printf("Toene:"); for (auto& t : g_tones) printf(" %u@%u", t.f, t.t); printf("\n");
  CHECK(tonesWith(2700) == 2 && g_tones.back().f == 0 && g_tones.back().duty == 0, "Muster 'fehler': 2 x 2700 Hz, danach still");
  CHECK(g_tones[0].duty == 150, "Lautstaerke mittel (Tastverhaeltnis 150/1024)");
  // Ton aus der Web-UI startet mitten im loop()-Durchlauf (now ist dann aelter als der Tonstart)
  g_tones.clear();
  server.inLoop = [] { g_millis += 2; req("/api/beep", HTTP_POST, R"({"play":"info"})"); };
  run(400);
  printf("Toene:"); for (auto& t : g_tones) printf(" %u@%u", t.f, t.t); printf("\n");
  CHECK(g_tones.size() >= 2 && g_tones[0].f == 2400 && g_tones[1].f == 0 && g_tones[1].t - g_tones[0].t >= 65,
        "Testton aus der Web-UI klingt die vollen 70 ms (nicht abgeschnitten)");
  std::cout << req("/api/beep", HTTP_POST, R"({"play":"quatsch"})") << "\n";

  // Dienst mit Fehler
  req("/api/services", HTTP_POST, R"({"services":[{"key":"server","icon":"server","type":"state","page":1,"timeout":120}]})");
  run(200);
  g_tones.clear();
  app.svcInput("server", "{\"s\":\"err\"}", "MQTT");
  run(1500);
  CHECK(tonesWith(2200) == 1 && tonesWith(1500) == 1, "neue Stoerung -> Ton 'stoerung'");
  JsonDocument st; deserializeJson(st, req("/api/state", HTTP_GET, ""));
  CHECK(st["alerts"]["pending"] == true && std::string(st["alerts"]["faults"][0] | "") == "server: Fehler", "Stoerung im Zustand (fuer das Banner)");
  CHECK(WiFiClient::outbox.find("statusdisplay/faults") != std::string::npos, "MQTT faults");
  // wiederholen nach 15 min
  g_tones.clear();
  g_millis += 15 * 60000UL; WiFiClient::inbox = std::string("\x20\x02\x00\x00", 4);
  app.svcInput("server", "{\"s\":\"err\"}", "MQTT");
  run(1500);
  CHECK(tonesWith(2200) == 1, "nach 15 min wiederholt");
  // quittieren per MQTT
  app.onMessage("cmd/beep", "ack");
  g_tones.clear();
  g_millis += 16 * 60000UL; WiFiClient::inbox = std::string("\x20\x02\x00\x00", 4);
  app.svcInput("server", "{\"s\":\"err\"}", "MQTT");
  run(1500);
  CHECK(tonesWith(2200) == 0 && !alerts.pending(), "quittiert -> keine Wiederholung");
  // behoben
  app.svcInput("server", "{\"s\":\"ok\"}", "MQTT");
  run(1500);
  CHECK(alerts.list().empty(), "behoben -> keine Stoerung mehr");

  // nachts (Display aus) stumm, Geruchsalarm trotzdem
  req("/api/cmd", HTTP_POST, R"({"mode":"off"})");
  run(500);
  g_tones.clear();
  app.svcInput("server", "{\"s\":\"err\"}", "MQTT");
  run(1500);
  CHECK(tonesWith(2200) == 0 && alerts.pending(), "Display aus -> stumm (Stoerung bleibt offen)");
  RackDev rd; rd.serial = "A1B2C3"; rd.alarm = true; rack.devs.push_back(rd);
  run(1500);
  CHECK(tonesWith(3000) == 5, "Geruchsalarm piept auch bei Display aus");
  g_tones.clear();
  g_millis += 31000; WiFiClient::inbox = std::string("\x20\x02\x00\x00", 4);
  run(1500);
  CHECK(tonesWith(3000) == 5, "Geruchsalarm alle 30 s");
  // BOOT kurz = quittieren
  g_bootPin = 0; run(300); g_bootPin = 1; run(100);
  CHECK(!alerts.pending(), "BOOT-Taste kurz -> quittiert");
  rack.devs.clear();
  app.svcInput("server", "{\"s\":\"ok\"}", "MQTT");
  req("/api/cmd", HTTP_POST, R"({"mode":"auto"})");
  run(1500);

  // Slaves piepen mit; Slave weg = Stoerung
  sl.role = ROLE_SLAVE; sl.setMac(SMAC); memcpy(g_nowSelf, SMAC, 6); sl.begin(12); memcpy(g_nowSelf, MMAC, 6);
  sl.onBeep = [](uint8_t p, const String& m) { slaveBeeps.push_back(p); slaveMel = m.c_str(); };
  run(2500);
  req("/api/link", HTTP_POST, R"({"action":"add","serial":"112233","name":"Oben"})");
  run(3000);
  std::cout << req("/api/beep", HTTP_POST, R"({"play":"alarm"})") << "\n";
  run(100);
  CHECK(slaveBeeps.size() == 1 && slaveBeeps[0] == BEEP_ALARM && slaveMel.empty(), "Slave bekommt den Ton per Funk");
  req("/api/beep", HTTP_POST, R"({"melodies":{"alarm":"Sirene:d=8,o=6,b=180:c,g,c,g"}})");
  req("/api/beep", HTTP_POST, R"({"play":"alarm"})");
  run(100);
  CHECK(slaveBeeps.size() == 2 && slaveMel == "Sirene:d=8,o=6,b=180:c,g,c,g", "eigene Melodie geht mit ans Slave (ab 3.27)");
  req("/api/beep", HTTP_POST, R"({"melodies":{"alarm":""}})");
  slaveBeeps.resize(1);
  req("/api/beep", HTTP_POST, R"({"slaves":false})");
  req("/api/beep", HTTP_POST, R"({"play":"info"})");
  run(100);
  CHECK(slaveBeeps.size() == 1, "Slaves aus -> nur der Master piept");
  // Slave verschwindet
  sl.role = ROLE_SOLO;   // hoert auf zu senden
  g_tones.clear();
  run(40000);
  deserializeJson(st, req("/api/state", HTTP_GET, ""));
  std::cout << "Stoerungen: " << st["alerts"]["faults"].as<std::string>() << "\n";
  CHECK(std::string(st["alerts"]["faults"][0] | "") == "Oben nicht erreichbar" && tonesWith(2200) == 1, "Slave weg -> Stoerung + Ton");
  // Prio-Text (Einstellung)
  req("/api/beep", HTTP_POST, R"({"prio":true})");
  g_tones.clear();
  req("/api/text", HTTP_POST, R"({"text":"Es klingelt","prio":true})");
  run(300);
  CHECK(tonesWith(2400) == 1, "Prio-Text -> kurzer Ton");
  // Einstellungen
  std::cout << req("/api/beep", HTTP_POST, R"({"repeat":999})") << "\n";
  req("/api/beep", HTTP_POST, R"({"on":false})");
  g_tones.clear();
  app.svcInput("server", "{\"s\":\"err\"}", "MQTT");
  run(1500);
  CHECK(tonesWith(2200) == 0 && !alerts.list().empty(), "Beeper aus -> neue Stoerung bleibt still");
  req("/api/beep", HTTP_POST, R"({"play":"info"})");
  run(200);
  CHECK(tonesWith(2400) == 1, "Test/cmd-beep geht trotzdem");
  CHECK(g_nvs["beep/on"] == "0", "Einstellung im Flash");
  // ---- Selbstueberwachung
  auto runK = [](int ms) { for (int t = 0; t < ms; t += 5000) { WiFiClient::inbox = std::string("\x20\x02\x00\x00", 4); run(5000); } };
  {
    JsonDocument sd; deserializeJson(sd, req("/api/settings", HTTP_GET, ""));
    std::cout << "diag: " << sd["info"]["diag"].as<std::string>() << "\n";
    CHECK(sd["info"]["diag"]["sockets"].as<int>() >= 0 && sd["info"]["diag"]["heap_block"].as<int>() > 0 && sd["info"]["diag"]["requests"].as<int>() > 10,
          "Diagnose: Sockets, groesster Block, Anfragen");
    runK(61000);
    CHECK(WiFiClient::outbox.find("statusdisplay/diag") != std::string::npos, "MQTT diag jede Minute");
    // Sockets aufbrauchen
    struct rlimit rl; getrlimit(RLIMIT_NOFILE, &rl); struct rlimit old = rl;
    std::vector<int> fds; int probe = socket(AF_INET, SOCK_STREAM, 0); close(probe);
    rl.rlim_cur = probe + 1; setrlimit(RLIMIT_NOFILE, &rl);
    for (;;) { int f = socket(AF_INET, SOCK_STREAM, 0); if (f < 0) break; fds.push_back(f); }
    ESP.restarted = false; server.stopped = 0;
    runK(35000);
    CHECK(server.stopped == 1 && !ESP.restarted, "keine Sockets: nach 30 s Webserver neu gestartet");
    runK(65000);
    CHECK(ESP.restarted && g_nvs["diag/why"] == "keine freien Sockets", "weiter keine Sockets: Neustart mit Grund");
    for (int f : fds) close(f);
    setrlimit(RLIMIT_NOFILE, &old);
    // Speicher zerstueckelt
    ESP.restarted = false; g_largestBlock = 5000;
    runK(65000);
    CHECK(ESP.restarted && g_nvs["diag/why"].find("Speicherwaechter: frei 229 kB, groesster Block 4 kB") == 0, "Speicher zerstueckelt: Neustart mit Grund und Zahlen");
    g_largestBlock = 90000;
    runK(15000);                                     // (Attrappe: nach dem "Neustart" laeuft es weiter)
    // kurz knapp (TLS-Handshake o. ae.) -> kein Neustart; eine Minute zu wenig frei -> Neustart
    ESP.restarted = false; g_freeHeap = 20000;
    runK(30000);
    g_freeHeap = 234567;
    runK(30000);
    CHECK(!ESP.restarted, "Speicher 30 s knapp, dann wieder gut: kein Neustart");
    g_freeHeap = 20000;
    runK(65000);
    CHECK(ESP.restarted && g_nvs["diag/why"].find("Speicherwaechter: frei 19 kB") == 0, "eine Minute < 24 kB frei: Neustart");
    g_freeHeap = 234567;
  }
  // ---- taeglicher Neustart
  {
    std::string sy = req("/api/sys", HTTP_GET, "");
    std::cout << "GET /api/sys: " << sy << "\n";
    CHECK(sy.find("\"daily_on\":false") != std::string::npos && sy.find("\"mem_guard\":{\"free\":24576,\"block\":10240}") != std::string::npos,
          "taeglicher Neustart ab Werk aus, Speicherwaechter-Grenzen in /api/sys");
    std::cout << req("/api/sys", HTTP_POST, R"({"daily_at":"25:00"})") << "\n";
    struct tm t; CHECK(localNow(t), "Uhrzeit gueltig");
    char at[6]; snprintf(at, 6, "%02d:%02d", t.tm_hour, (t.tm_min + 1) % 60);   // naechste Minute
    req("/api/sys", HTTP_POST, std::string("{\"daily_on\":true,\"daily_dark\":true,\"daily_at\":\"") + at + "\"}");
    ESP.restarted = false;
    runK(70000);                                     // Display an -> kein Neustart
    CHECK(!ESP.restarted, "Display an + 'nur wenn aus' -> kein Neustart");
    localNow(t); snprintf(at, 6, "%02d:%02d", t.tm_hour, t.tm_min);
    req("/api/sys", HTTP_POST, std::string("{\"daily_at\":\"") + at + "\"}");
    req("/api/cmd", HTTP_POST, R"({"mode":"off"})");
    runK(15000);
    CHECK(ESP.restarted && g_nvs["diag/why"] == "taeglicher Neustart" && g_nvs["sys/dmin"] == std::to_string(t.tm_hour * 60 + t.tm_min), "Display aus -> taeglicher Neustart");
    CHECK(g_nvs["diag/quiet"] == "1", "naechtlicher Neustart merkt sich: dunkel starten");
    // Slave nach naechtlichem Neustart: bis zum ersten Paket dunkel statt "SLAVE ... warte"
    { Link q; q.role = ROLE_SLAVE; uint8_t qm[6] = {1,2,3,4,5,6}; q.setMac(qm); q.quietStart = true;
      Display qd(12); qd.power(true);
      uint32_t t0 = g_millis; g_millis = 5000; q.slaveDraw(qd, millis()); qd.show();
      CHECK(!qd.isOn(), "Slave startet nachts dunkel");
      g_millis = 61000; q.slaveDraw(qd, millis());
      CHECK(qd.isOn(), "nach 60 s ohne Master: wieder 'warte' sichtbar");
      g_millis = t0; }
    req("/api/cmd", HTTP_POST, R"({"mode":"auto"})");
    req("/api/sys", HTTP_POST, R"({"daily_on":false})");
  }
  // Hardware: Summer-Pin pruefen
  std::cout << req("/api/hw", HTTP_POST, R"({"action":"save","buzzer":19})") << "\n";
  std::string hr = req("/api/hw", HTTP_POST, R"({"action":"save","buzzer":1,"volume":3})");
  std::cout << hr << "\n";
  CHECK(hr.find("Neustart") == std::string::npos && g_nvs["hw/buz"] == "1" && g_nvs["hw/vol"] == "3", "Summer-Pin/Lautstaerke gespeichert, ohne Neustart");
  CHECK(beeper.gpio() == 1 && g_ledcPin == 1, "Summer haengt sofort am neuen Pin");
  g_tones.clear();
  std::string bt = req("/api/beep", HTTP_POST, R"({"play":"fehler"})");
  run(50);
  CHECK(bt.find("GPIO 1") != std::string::npos && !g_tones.empty() && g_tones[0].f == 2700, "Ton testen klingt am neuen Pin");
  req("/api/hw", HTTP_POST, R"({"action":"save","buzzer":-1,"restart":false})");
  CHECK(!beeper.present() && g_ledcPin == -1, "Summer 'keiner': Pin freigegeben");
  bt = req("/api/beep", HTTP_POST, R"({"play":"fehler"})");
  std::cout << bt << "\n";
  // Dienstwert kommt im selben loop()-Durchlauf an, in dem die Stoerungspruefung laeuft -> nicht "keine Daten"
  { ServiceState st; st.cfg.timeout = 60; uint32_t n0 = millis(); g_millis += 3; st.update("err");
    CHECK(!st.stale(n0), "frisch empfangener Wert gilt nicht als veraltet (kein Stoerungs-Flackern)");
    CHECK(st.stale(n0 + 61004), "nach Ablauf der Zeit veraltet"); }
  std::cout << (fails ? "FEHLER: " : "ALLES OK ") << fails << "\n";
  return fails ? 1 : 0;
}
