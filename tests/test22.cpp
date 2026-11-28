// Eigener Prio-Text je Display im Verbund: REST/MQTT, Vorrang, Anzeige auf dem richtigen Slave, Flash, Nacht
#include "../Statusdisplay/Statusdisplay.ino"
#include "../Statusdisplay/Web.cpp"
#include "HTTPClient.h"
#include "Preferences.h"
#include "esp_now.h"
#include <iostream>
#include <random>

static const uint8_t MMAC[6] = {0x24, 0x58, 0x7C, 0xA1, 0xB2, 0xC3};
static const uint8_t SMAC[6] = {0x24, 0x58, 0x7C, 0x11, 0x22, 0x33};
static const uint8_t S2MAC[6] = {0x24, 0x58, 0x7C, 0x44, 0x55, 0x66};
std::string screenAscii();
static Link sl, sl2;                     // Slaves
static Display sd(12), sd2(8);           // ihre Displays (Slave 2: nur 8 Module)
static bool deliverOn = true;
static double dropRate = 0;
static std::mt19937 rng(42);
static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { fails++; std::cout << "FEHLER: " << msg << "\n"; } else std::cout << "ok: " << msg << "\n"; } while (0)

static std::string ascii(const Display& d) {
  std::string o;
  const uint8_t* f = d.frame();
  int n = d.modules();
  for (int y = 0; y < 8; y++) {
    for (int x = 0; x < n * 8; x++) o += (f[y * n + (x >> 3)] & (0x80 >> (x & 7))) ? '#' : '.';
    o += '\n';
  }
  return o;
}
static std::string req(const char* path, HTTPMethod method, const std::string& body, const std::map<std::string, std::string>& args = {}) {
  server.argv.clear(); server.authOk = true;
  if (body.size()) server.argv["plain"] = body;
  for (auto& kv : args) server.argv[kv.first] = kv.second;
  server.find(path, method)->fn();
  return server.body;
}
static bool fakeOldFw = false;          // Beacons von 112233 als "3.0" ausgeben
static bool fakeV31 = false;            // Beacons von 112233 im v3.1-Format (ohne Build)
static bool sawUpdate = false;
static uint32_t updToken = 0;
static uint32_t beaconBuild = 0, beaconLen = 0;   // so liest ein v3.2-v3.6-Master den Beacon (build ab Byte 14)
static void deliver() {
  // Pakete zustellen (Funk ist Broadcast/Unicast an MAC)
  for (size_t k = 0; k < g_air.size(); k++) {
    AirPkt p = g_air[k];
    if (p.data.size() > 3 && p.data[3] == 7) { sawUpdate = true; memcpy(&updToken, p.data.data() + 15 + 6, 4); }
    if (p.data.size() >= 15 + 18 && p.data[3] == 1 && memcmp(p.from, SMAC, 6) == 0) { memcpy(&beaconBuild, p.data.data() + 15 + 14, 4); beaconLen = p.data.size() - 15; }
    if (fakeV31 && p.data[3] == 1 && memcmp(p.from, SMAC, 6) == 0) p.data.resize(15 + 14);
    if (fakeOldFw && p.data[3] == 1 && memcmp(p.from, SMAC, 6) == 0) memcpy(p.data.data() + 15 + 5, "3.0\0\0\0\0\0", 8);
    if (!deliverOn) continue;
    if (dropRate > 0 && std::uniform_real_distribution<double>(0, 1)(rng) < dropRate) continue;
    bool bc = memcmp(p.to, "\xFF\xFF\xFF\xFF\xFF\xFF", 6) == 0;
    if (memcmp(p.from, MMAC, 6) != 0 && (bc || memcmp(p.to, MMAC, 6) == 0)) verbund.rx(p.from, p.data.data(), p.data.size(), -48);
    if (memcmp(p.from, SMAC, 6) != 0 && (bc || memcmp(p.to, SMAC, 6) == 0)) sl.rx(p.from, p.data.data(), p.data.size(), -61);
    if (memcmp(p.from, S2MAC, 6) != 0 && (bc || memcmp(p.to, S2MAC, 6) == 0)) sl2.rx(p.from, p.data.data(), p.data.size(), -70);
  }
  g_air.clear();
}
static uint32_t pktCount = 0;
static void slaves() {
  uint32_t now = millis();
  memcpy(g_nowSelf, SMAC, 6); sl.loop(now);
  memcpy(g_nowSelf, S2MAC, 6); sl2.loop(now);
  memcpy(g_nowSelf, MMAC, 6);
  sl.slaveDraw(sd, now); sd.show();
  sl2.slaveDraw(sd2, now); sd2.show();
}
// gleiche Bilder Master-Zone <-> Slave zaehlen
static int same = 0, diff = 0;
static void run(int ms, bool compare = false) {
  for (int t = 0; t < ms; t += 5) {
    loop();
    pktCount += g_air.size();
    deliver();
    slaves();
    deliver();
    if (compare && app.zoneCount() > 1 && app.zoneDisplay(1)->W == sd.W) {
      Display* z = app.zoneDisplay(1);
      if (memcmp(z->frame(), sd.frame(), 96) == 0) same++; else diff++;
    }
    delay(3);
  }
}
static void show(const char* what) {
  std::cout << "--- " << what << "\nMaster:\n" << screenAscii() << "Slave 112233:\n" << ascii(sd);
}
static std::string ref(int modules, const char* s) {   // so sieht ein stehender (passender) Text aus
  Display r(modules);
  r.clear();
  r.loopText(s, r.textWidth(s), 0, false, SCROLL_MS);
  r.show();
  return ascii(r);
}
static JsonDocument state() { JsonDocument d; deserializeJson(d, req("/api/state", HTTP_GET, "")); return d; }

int main() {
  WiFiClient::inbox = std::string("\x20\x02\x00\x00", 4);
  g_nvs["net/ssid"] = "Lowies Bude";
  g_nvs["link/role"] = "1";
  memcpy(g_nowSelf, MMAC, 6);
  setup();
  run(200);
  sl.role = ROLE_SLAVE; sl.setMac(SMAC); memcpy(g_nowSelf, SMAC, 6); sl.begin(12);
  sl2.role = ROLE_SLAVE; sl2.setMac(S2MAC); memcpy(g_nowSelf, S2MAC, 6); sl2.begin(8);
  memcpy(g_nowSelf, MMAC, 6);
  run(2500);
  req("/api/link", HTTP_POST, R"({"action":"add","serial":"112233","name":"Oben"})");
  req("/api/link", HTTP_POST, R"({"action":"add","serial":"445566","name":"Unten"})");
  run(3000);
  CHECK(app.zoneCount() == 3 && sl.contact() && sl2.contact(), "Master + 2 Slaves gekoppelt");

  // eigener Prio-Text fuer "Oben" (per Name, Gross/klein egal)
  std::string r = req("/api/text", HTTP_POST, R"({"text":"Paket da","prio":true,"zone":"oben"})");
  std::cout << r << "\n";
  run(1500);
  show("eigener Prio-Text auf Oben");
  JsonDocument s = state();
  CHECK(s["app"]["zones"][1]["prio"] == "Paket da" && s["app"]["zones"][1]["show"] == "prio", "Zone Oben: eigener Prio-Text");
  CHECK(s["app"]["zones"][0]["show"] != "prio" && s["app"]["zones"][2]["show"] != "prio" && s["app"]["prio"] == "", "Master und Unten unberuehrt, kein gemeinsamer Prio-Text");
  CHECK(ascii(sd) == ref(12, "Paket da"), "Slave Oben zeigt den Text");
  CHECK(ascii(sd2) != ref(8, "Paket da"), "Slave Unten zeigt ihn nicht");
  CHECK(g_nvs["app/zprio"].find("112233") != std::string::npos && g_nvs["app/zprio"].find("Paket da") != std::string::npos, "im Flash");

  // Fehlerfaelle
  r = req("/api/text", HTTP_POST, R"({"text":"x","prio":true,"zone":"Keller"})");
  CHECK(r.find("unbekanntes Display") != std::string::npos, "unbekanntes Display abgelehnt");
  r = req("/api/text", HTTP_POST, R"({"text":"x","zone":"Oben"})");
  CHECK(r.find("nur zusammen mit prio") != std::string::npos, "zone ohne prio abgelehnt");

  // gemeinsamer Prio-Text: Oben behaelt seinen eigenen
  req("/api/text", HTTP_POST, R"({"text":"Klingel","prio":true})");
  run(1500);
  show("gemeinsamer + eigener Prio-Text");
  CHECK(ascii(sd) == ref(12, "Paket da"), "Oben: eigener hat Vorrang vor dem gemeinsamen");
  CHECK(ascii(sd2) == ref(8, "Klingel"), "Unten: gemeinsamer Prio-Text");
  CHECK(screenAscii() == ref(12, "Klingel"), "Master: gemeinsamer Prio-Text");

  // per MQTT fuer Unten (Seriennummer), blinkend
  app.onMessage("text", R"({"text":"Muell","prio":true,"blink":true,"zone":"445566"})");
  run(300);
  s = state();
  CHECK(s["app"]["zones"][2]["prio"] == "Muell" && s["app"]["zones"][2]["prio_blink"] == true, "MQTT mit Seriennummer, blinkend");
  // /api/status (ioBroker) nennt die eigenen Texte je Slave
  std::string stj = req("/api/status", HTTP_GET, "");
  CHECK(stj.find(R"("serial":"112233")") != std::string::npos && stj.find(R"("prio":"Paket da")") != std::string::npos &&
        stj.find(R"("prio":"Muell")") != std::string::npos, "/api/status: prio je Slave");

  // gemeinsamen beenden: eigene bleiben
  req("/api/cmd", HTTP_POST, R"({"prio_clear":true})");
  run(1500);
  CHECK(ascii(sd) == ref(12, "Paket da") && screenAscii() != ref(12, "Klingel"), "gemeinsamer weg, eigener bleibt");
  // eigenen beenden per Name (GET-Parameter wie aus einem Skript)
  std::cout << req("/api/cmd", HTTP_POST, "", {{"prio_clear", "Oben"}}) << "\n";
  run(1500);
  s = state();
  CHECK(s["app"]["zones"][1]["prio"].isNull() && ascii(sd) != ref(12, "Paket da"), "Oben beendet");
  r = req("/api/cmd", HTTP_POST, R"({"prio_clear":"Keller"})");
  CHECK(r.find("\"ok\":false") != std::string::npos, "beenden fuer unbekanntes Display abgelehnt");

  // Nacht: Zeitplan "immer aus", Prio weckt -> nur Unten (eigener Prio) leuchtet
  req("/api/schedule", HTTP_POST, R"({"day":6,"prio_wake":true,"rules":[{"days":127,"from":"00:00","to":"00:00","act":"off"}]})");
  run(1500);
  CHECK(!disp.isOn() && !sd.isOn() && sd2.isOn(), "Zeitplan aus: Master und Oben dunkel, Unten (eigener Prio) leuchtet");
  std::string fr = req("/api/frame", HTTP_GET, "", {{"zone", "all"}});
  {
    std::vector<std::string> L; size_t a = 0, b;
    while ((b = fr.find('\n', a)) != std::string::npos) { L.push_back(fr.substr(a, b - a)); a = b + 1; }
    L.push_back(fr.substr(a));
    auto lit = [](const std::string& l) { size_t p = l.find(','); p = l.find(',', p + 1); return l[p + 1]; };
    CHECK(L.size() == 3 && lit(L[0]) == '0' && lit(L[1]) == '0' && lit(L[2]) == '1', "Live-Vorschau: nur Unten an");
  }
  req("/api/schedule", HTTP_POST, R"({"prio_wake":false})");
  run(1500);
  CHECK(!sd2.isOn(), "ohne 'Prio weckt' bleibt auch Unten dunkel");
  req("/api/schedule", HTTP_POST, R"({"prio_wake":true,"rules":[]})");
  run(1500);
  CHECK(disp.isOn() && sd.isOn() && sd2.isOn(), "Zeitplan wieder normal: alle an");

  // Neustart: eigener Prio-Text kommt aus dem Flash zurueck
  std::string saved = g_nvs["app/zprio"];
  CHECK(saved.find("445566") != std::string::npos && saved.find("\"b\":true") != std::string::npos, "Flash: Unten blinkend");
  // alle beenden
  req("/api/cmd", HTTP_POST, R"({"prio_clear":"alle"})");
  run(300);
  s = state();
  CHECK(s["app"]["zones"][2]["prio"].isNull() && g_nvs["app/zprio"] == "", "prio_clear=alle beendet auch die eigenen");
  // Laden: App mit gespeichertem Text neu starten (nur den Flash-Teil)
  g_nvs["app/zprio"] = saved;
  app.begin();
  run(1500);
  s = state();
  CHECK(s["app"]["zones"][2]["prio"] == "Muell", "nach Neustart wieder da");

  std::cout << (fails ? "FEHLER " : "ALLES OK ") << fails << "\n";
  return fails ? 1 : 0;
}
