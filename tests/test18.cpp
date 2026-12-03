// Verbund-Test: Master (globales app/verbund) + simulierter Slave (eigenes Link-Objekt, virtuelles Display)
#include "../Statusdisplay/Statusdisplay.ino"
#include "../Statusdisplay/Web.cpp"
#include "HTTPClient.h"
#include "Preferences.h"
#include "esp_now.h"
#include <iostream>
#include <fstream>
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
static bool fakeNewFw = false;         // Beacons von 112233 als "3.99" (abweichend, aber online-faehig)
static bool fakeOldFw = false;          // Beacons von 112233 als "3.0" ausgeben
static bool fakeV31 = false;            // Beacons von 112233 im v3.1-Format (ohne Build)
static bool fakeV321 = false;           // Beacons von 112233 im v3.14-v3.21-Format (ohne Chip)
static bool sawUpdate = false, sawUpdNet = false;
static uint32_t updToken = 0;
static uint32_t beaconBuild = 0, beaconLen = 0;   // so liest ein v3.2-v3.6-Master den Beacon (build ab Byte 14)
static void deliver() {
  // Pakete zustellen (Funk ist Broadcast/Unicast an MAC)
  for (size_t k = 0; k < g_air.size(); k++) {
    AirPkt p = g_air[k];
    if (p.data.size() > 3 && p.data[3] == 10) sawUpdNet = true;
    if (p.data.size() > 3 && p.data[3] == 7) { sawUpdate = true; memcpy(&updToken, p.data.data() + 15 + 6, 4); }
    if (p.data.size() >= 15 + 18 && p.data[3] == 1 && memcmp(p.from, SMAC, 6) == 0) { memcpy(&beaconBuild, p.data.data() + 15 + 14, 4); beaconLen = p.data.size() - 15; }
    if (fakeV31 && p.data[3] == 1 && memcmp(p.from, SMAC, 6) == 0) p.data.resize(15 + 14);
    if (fakeV321 && p.data[3] == 1 && memcmp(p.from, SMAC, 6) == 0) p.data.resize(15 + 19);
    if (fakeNewFw && p.data[3] == 1 && memcmp(p.from, SMAC, 6) == 0) memcpy(p.data.data() + 15 + 5, "3.99\0\0\0\0", 8);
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

int main() {
  WiFiClient::inbox = std::string("\x20\x02\x00\x00", 4);
  g_nvs["net/ssid"] = "Lowies Bude";
  g_nvs["link/role"] = "1";                          // Master
  memcpy(g_nowSelf, MMAC, 6);
  setup();
  run(200);
  g_http["http://feed.test/a"] = {200, "", "<rss><item><title>Schlagzeile Nummer Eins ist ziemlich lang</title></item><item><title>Kurz</title></item><item><title>Dritte Meldung des Tages</title></item></rss>"};
  req("/api/rss", HTTP_POST, R"({"url":"http://feed.test/a","name":"X","interval":5,"items":3,"per_cycle":1,"enabled":true})");
  run(200);
  CHECK(verbund.ready() && verbund.serial == "A1B2C3", "Master bereit, Seriennummer A1B2C3");

  // Slaves starten
  sl.role = ROLE_SLAVE; sl.setMac(SMAC); memcpy(g_nowSelf, SMAC, 6); sl.begin(12);
  sl2.role = ROLE_SLAVE; sl2.setMac(S2MAC); memcpy(g_nowSelf, S2MAC, 6); sl2.begin(8);
  memcpy(g_nowSelf, MMAC, 6);
  run(300);
  show("Slave vor dem ersten Kontakt");
  CHECK(!sl.contact() && sd.isOn(), "Slave wartet (an, kein Kontakt)");

  // Suchen
  run(2500);
  std::string js = req("/api/link", HTTP_GET, "");
  std::cout << "GET /api/link: " << js << "\n";
  CHECK(js.find("\"found\":[{\"serial\":\"112233\"") != std::string::npos || js.find("\"serial\":\"112233\",\"modules\":12") != std::string::npos, "Slave 112233 in der Suchliste");
  CHECK(js.find("445566") != std::string::npos, "Slave 445566 in der Suchliste");

  // Fehlerfaelle beim Hinzufuegen
  std::cout << req("/api/link", HTTP_POST, R"({"action":"add","serial":"xyz"})") << "\n";
  std::cout << req("/api/link", HTTP_POST, R"({"action":"add","serial":"A1B2C3"})") << "\n";
  // Hinzufuegen (per GET-Parametern wie aus einem Skript)
  std::cout << req("/api/link", HTTP_POST, "", {{"action", "add"}, {"serial", "112233"}, {"name", "Oben"}}) << "\n";
  std::cout << req("/api/link", HTTP_POST, R"({"action":"add","serial":"445566","name":"Unten"})") << "\n";
  run(3000, true);
  show("gekoppelt, ohne Szenen (Slave = Uhr)");
  std::cout << "sl.master=" << sl.master.c_str() << " sl2.master=" << sl2.master.c_str() << "\n";
  CHECK(sl.master == "A1B2C3" && sl2.master == "A1B2C3", "beide Slaves gekoppelt");
  CHECK(app.zoneCount() == 3 && app.zoneDisplay(2)->W == 64, "3 Zonen, Zone 2 ist 64 px breit");
  CHECK(sl.contact() && sd.isOn(), "Slave hat Kontakt");
  CHECK(g_nvs["link/master"] == "A1B2C3", "Slave-Kopplung im Flash");
  std::cout << "Uhr gleich: " << same << " / verschieden: " << diff << "\n";
  CHECK(diff == 0 || same > diff * 20, "Slave zeigt dasselbe wie die Master-Zone");
  js = req("/api/link", HTTP_GET, "");
  std::cout << "GET /api/link: " << js << "\n";
  CHECK(js.find("\"online\":true") != std::string::npos && js.find("\"paired\":true") != std::string::npos, "Slaves online + gekoppelt");

  // Szenen
  std::string sc = R"({"steps":[
     {"until":"time","sec":4,"c":{"M":"clock","112233":"p1","445566":"blank"}},
     {"until":"text","sec":5,"c":{"M":"news","112233":"news","445566":"clock"}},
     {"until":"time","sec":3,"c":{"M":"pages","112233":"clock","445566":"news"}}],
     "prio":["*"],"text":["M","112233"]})";
  std::cout << "POST /api/scenes: " << req("/api/scenes", HTTP_POST, sc) << "\n";
  std::cout << "Fehler: " << req("/api/scenes", HTTP_POST, R"({"steps":[{"c":{"M":"quatsch"}}]})") << "\n";
  std::cout << "Fehler: " << req("/api/scenes", HTTP_POST, R"({"steps":[{"c":{"112233":"auto"}}]})") << "\n";
  std::cout << "GET /api/scenes: " << req("/api/scenes", HTTP_GET, "") << "\n";
  app.svcInput("pv", "5000", "MQTT");
  same = diff = 0;
  int lastStep = -2;
  uint32_t stepStart = millis();
  for (int i = 0; i < 7000; i++) {          // ~35 s
    run(5, true);
    JsonDocument st;
    deserializeJson(st, req("/api/state", HTTP_GET, ""));
    int s = st["app"]["scene_step"] | -1;
    if (s != lastStep) {
      std::cout << "t=" << millis() / 1000.0 << "s Schritt " << s << " (vorher " << (millis() - stepStart) / 1000.0 << " s) Zonen:";
      for (JsonObject z : st["app"]["zones"].as<JsonArray>()) std::cout << " " << z["name"].as<String>().c_str() << "=" << z["show"].as<String>().c_str();
      std::cout << "\n";
      if (s == 1) { run(600, true); show("Schritt 2: News auf Master und Slave"); }
      lastStep = s;
      stepStart = millis();
    }
  }
  std::cout << "Szenen: gleich " << same << " / verschieden " << diff << "\n";
  CHECK(same > diff * 20, "Slave folgt der Master-Zone (auch Lauftext)");

  // Lauftext (Text-Zonen: Master + Oben)
  req("/api/text", HTTP_POST, R"({"text":"Waschmaschine fertig!"})");
  run(400, true);
  show("Lauftext auf Master + Slave");
  JsonDocument st;
  deserializeJson(st, req("/api/state", HTTP_GET, ""));
  std::cout << "Zonen:";
  for (JsonObject z : st["app"]["zones"].as<JsonArray>()) std::cout << " " << z["name"].as<String>().c_str() << "=" << z["show"].as<String>().c_str();
  std::cout << "\n";
  CHECK(std::string(st["app"]["zones"][0]["show"] | "") == "text" && std::string(st["app"]["zones"][1]["show"] | "") == "text" &&
        std::string(st["app"]["zones"][2]["show"] | "") != "text", "Lauftext auf Master + Oben, nicht auf Unten");

  // Prio, langer Text (mehrere Funkpakete)
  std::string lang = "PRIO ";
  for (int i = 0; i < 30; i++) lang += "Wort" + std::to_string(i) + " äöü ";
  req("/api/text", HTTP_POST, "{\"text\":\"" + lang + "\",\"prio\":true}");
  same = diff = 0;
  run(1500, true);
  show("langer Prio-Text");
  std::cout << "Prio: gleich " << same << " / verschieden " << diff << " (Text " << lang.size() << " Byte)\n";
  CHECK(same > diff * 20, "langer Prio-Text kommt in Stuecken an");
  req("/api/text", HTTP_POST, R"({"text":"","prio":true})");

  // Paketverlust 30 %
  dropRate = 0.3; same = diff = 0;
  run(4000, true);
  std::cout << "30% Verlust: gleich " << same << " / verschieden " << diff << "\n";
  CHECK(same > diff * 3, "bei 30 % Paketverlust meist synchron");
  dropRate = 0;

  // Identifizieren
  std::cout << req("/api/link", HTTP_POST, R"({"action":"identify","serial":"112233"})") << "\n";
  run(450);
  show("Identifizieren");
  run(7000);

  // Verbindungsverlust
  deliverOn = false;
  run(6000);
  CHECK(sd.isOn(), "nach 6 s noch an (Timeout 8 s)");
  run(3000);
  CHECK(!sd.isOn(), "Slave aus nach Verbindungsverlust");
  deliverOn = true;
  run(2500);
  CHECK(sd.isOn(), "Slave wieder an");

  // Master aus -> Slaves aus
  req("/api/cmd", HTTP_POST, R"({"mode":"off"})");
  run(1500);
  std::cout << "off: sd=" << sd.isOn() << " sd2=" << sd2.isOn() << "\n";
  CHECK(!sd.isOn() && !sd2.isOn(), "Modus off -> Slaves aus");
  req("/api/cmd", HTTP_POST, R"({"mode":"auto"})");
  run(1500);
  CHECK(sd.isOn() && sd2.isOn(), "Modus auto -> Slaves an");

  // Modus clock gilt fuer alle
  req("/api/cmd", HTTP_POST, R"({"mode":"clock"})");
  run(500);
  deserializeJson(st, req("/api/state", HTTP_GET, ""));
  CHECK(std::string(st["app"]["zones"][2]["show"] | "") == "clock", "Modus clock auf allen Zonen");
  req("/api/cmd", HTTP_POST, R"({"mode":"auto"})");

  // Vorschau aller Zonen
  std::string fr = req("/api/frame", HTTP_GET, "", {{"zone", "all"}});
  int lines = std::count(fr.begin(), fr.end(), '\n') + 1;
  std::cout << "/api/frame?zone=all: " << lines << " Zeilen, Zeile 3 beginnt mit " << fr.substr(fr.rfind('\n') + 1, 8) << "\n";
  CHECK(lines == 3 && fr.substr(fr.rfind('\n') + 1, 3) == "64,", "Vorschau je Zone");
  // LED-Farbe: stellt jeder Slave selbst ein (Hardware) und meldet sie im Beacon
  CHECK(req("/api/link", HTTP_GET, "").find("\"led\":\"r\"") != std::string::npos, "Slaves melden ihre Farbe (ab Werk rot)");
  printf("Beacon: %u Byte, Build an Byte 14: %08x (eigener Build %08x)\n", (unsigned)beaconLen, (unsigned)beaconBuild, (unsigned)fwBuild());
  CHECK(beaconLen == 20 && beaconBuild == fwBuild(), "Beacon: Build bleibt an Byte 14, Farbe und Chip kommen hinten dran (aeltere Master lesen weiter richtig)");
  {
    std::string st = req("/api/status", HTTP_GET, "");
    std::cout << "/api/status: " << st.size() << " Byte\n" << st.substr(st.find("\"faults")) << "\n";
    CHECK(st.find("\"device\":\"statusdisplay\"") != std::string::npos && st.find("\"role\":\"master\"") != std::string::npos &&
          st.find("\"serial\":\"112233\",\"name\":\"Oben\",\"online\":true") != std::string::npos && st.find("\"led\":\"r\"") != std::string::npos,
          "/api/status: Geraet, Rolle und Slaves mit Name, online und LED-Farbe");
    CHECK(st.size() < 3000, "/api/status bleibt kompakt");
  }
  req("/api/link", HTTP_POST, R"({"action":"led","serial":"112233","color":"g"})");
  CHECK(server.code == 400, "Farbe laesst sich am Master nicht mehr setzen");
  sl.myLed = 'g'; sl2.myLed = 'b';
  run(2500);
  fr = req("/api/frame", HTTP_GET, "", {{"zone", "all"}});
  {
    std::vector<char> col; size_t p = 0;
    while (true) { size_t e = fr.find('\n', p); std::string l = fr.substr(p, e == std::string::npos ? std::string::npos : e - p);
      col.push_back(l.back()); if (e == std::string::npos) break; p = e + 1; }
    printf("Farben je Zone: %c %c %c\n", col[0], col[1], col[2]);
    CHECK(col.size() == 3 && col[0] == 'r' && col[1] == 'g' && col[2] == 'b', "Vorschau: Master rot (Standard), Slaves gruen und blau");
  }
  CHECK(req("/api/link", HTTP_GET, "").find("\"led\":\"b\"") != std::string::npos, "Slave-Liste zeigt die Farbe");

  // Umbenennen / Reihenfolge
  std::cout << req("/api/link", HTTP_POST, R"({"action":"rename","serial":"445566","name":"Ganz unten"})") << "\n";
  std::cout << req("/api/link", HTTP_POST, R"({"action":"move","serial":"445566","dir":-1})") << "\n";
  run(200);
  deserializeJson(st, req("/api/state", HTTP_GET, ""));
  CHECK(std::string(st["app"]["zones"][1]["name"] | "") == "Ganz unten", "Reihenfolge/Name geaendert");
  req("/api/link", HTTP_POST, R"({"action":"move","serial":"445566","dir":1})");

  // Entfernen -> Slave entkoppelt, wartet
  std::cout << req("/api/link", HTTP_POST, R"({"action":"remove","serial":"445566"})") << "\n";
  run(1000);
  CHECK(sl2.master == "" && !sl2.contact(), "entfernter Slave entkoppelt");
  CHECK(app.zoneCount() == 2, "Zone entfernt");
  std::cout << "Slave 445566:\n" << ascii(sd2);

  // Anderer Master versucht zu uebernehmen (ohne force) -> Slave bleibt
  {
    Link other; other.role = ROLE_MASTER; uint8_t om[6] = {0x24, 0x58, 0x7C, 0x99, 0x88, 0x77};
    other.setMac(om); memcpy(g_nowSelf, om, 6); other.begin(12);
    run(2200);
    memcpy(g_nowSelf, om, 6);
    // Beacon von 112233 an "other" geben
    std::cout << "anderer Master: " << other.add("112233", "", false).c_str() << "\n";
    memcpy(g_nowSelf, MMAC, 6);
    deliver();
    run(500);
    CHECK(sl.master == "A1B2C3", "Slave bleibt beim eigenen Master");
  }

  // Netzschluessel: Master bekommt einen, Slave nicht -> keine Verbindung
  verbund.key = "geheim"; verbund.save();
  run(9500);
  CHECK(!sd.isOn(), "anderer Netzschluessel -> Slave hoert nichts mehr");
  sl.key = "geheim"; sl.save();
  run(3000);
  CHECK(sd.isOn(), "gleicher Netzschluessel -> wieder verbunden");

  // Slave loest die Kopplung selbst
  sl.unpair();
  run(3000);
  CHECK(sl.master == "A1B2C3", "Master koppelt den Slave wieder (steht noch in seiner Liste)");

  // Rollenwechsel ueber die API
  std::cout << req("/api/link", HTTP_POST, R"({"action":"role","role":"bogus"})") << "\n";
  std::cout << req("/api/link", HTTP_POST, R"({"action":"role","role":"master","key":"geheim"})") << "\n";

  // ---- Firmware an Slave
  {
    g_flashImage.clear();
    for (int i = 0; i < 60000; i++) g_flashImage += (char)(i * 7 + 3);
    fakeOldFw = true;
    run(2500);
    std::string lj = req("/api/link", HTTP_GET, "");
    CHECK(lj.find("\"fw\":\"3.0\"") != std::string::npos, "Master sieht Slave mit alter Version");
    std::cout << "ohne Code: " << req("/fw.bin", HTTP_GET, "", {{"t", "1234"}}).substr(0, 20) << " (" << server.code << ")\n";
    CHECK(server.code == 403, "/fw.bin ohne gueltigen Code -> 403");
    sawUpdate = false;
    std::cout << req("/api/link", HTTP_POST, R"({"action":"update","serial":"112233"})") << "\n";
    run(30);
    CHECK(sawUpdate && sl.updatePending(), "Slave bekommt Update-Angebot");
    char tk[9]; snprintf(tk, 9, "%08lx", (unsigned long)updToken);
    std::string bin = req("/fw.bin", HTTP_GET, "", {{"t", tk}});
    CHECK(server.code == 200 && bin == g_flashImage && server.contentLen == g_flashImage.size(), "Master liefert seine Firmware (60000 Byte)");
    g_http[std::string("http://192.168.1.50:80/fw.bin?t=") + tk] = {200, "", bin};
    ESP.restarted = false;
    sl.runUpdate(sd);
    CHECK(Update.written == 60000 && Update.ended && ESP.restarted, "Slave schreibt 60000 Byte, prueft und startet neu");
    std::cout << "Slave-Display waehrend Update:\n" << ascii(sd);
    lj = req("/api/link", HTTP_GET, "");
    CHECK(lj.find("\"upd\":\"running\"") != std::string::npos, "Master zeigt 'laeuft'");
    fakeOldFw = false;                       // "neue" Version meldet sich
    run(5000);
    lj = req("/api/link", HTTP_GET, "");
    CHECK(lj.find("\"upd\"") == std::string::npos, "Update fertig erkannt");
    // Wie im echten loop(): now wird VOR web.loop() geholt, der Klick startet das Update im selben Durchlauf
    fakeOldFw = true;
    run(2500);
    server.inLoop = [] { g_millis += 2; req("/api/link", HTTP_POST, R"({"action":"update","serial":"112233"})"); };
    loop();
    lj = req("/api/link", HTTP_GET, "");
    CHECK(lj.find("\"upd\":\"running\"") != std::string::npos, "Update im selben loop()-Durchlauf gestartet: laeuft, kein Fehlalarm");
    fakeOldFw = false;
    run(5000);
    lj = req("/api/link", HTTP_GET, "");
    CHECK(lj.find("\"upd\"") == std::string::npos, "... und wird danach als fertig erkannt");
    fakeOldFw = true;                        // Fehlerfall: Slave bleibt auf der alten Version
    // Fehlerfall: Download klappt nicht
    std::cout << req("/api/link", HTTP_POST, R"({"action":"update","serial":"112233"})") << "\n";
    run(30);
    g_http.clear();
    sl.runUpdate(sd);
    run(4500);
    lj = req("/api/link", HTTP_GET, "");
    std::cout << lj.substr(lj.find("\"upd"), 80) << "\n";
    CHECK(lj.find("\"upd\":\"failed\"") != std::string::npos && lj.find("Download") != std::string::npos, "Fehler wird am Master angezeigt");
    fakeOldFw = false; run(3000);
    lj = req("/api/link", HTTP_GET, "");
    CHECK(lj.find("\"upd\"") == std::string::npos, "Slave inzwischen aktuell (z. B. per Browser) -> Fehlermeldung verschwindet");
    // Auto-Update
    fakeOldFw = true; sawUpdate = false;
    std::cout << req("/api/link", HTTP_POST, R"({"action":"autoupd","on":true})") << "\n";
    run(3000);
    CHECK(!sawUpdate, "Auto: nicht sofort nach Fehler (10 min Pause)");
    g_millis += 610000;
    WiFiClient::inbox = std::string("\x20\x02\x00\x00", 4);   // MQTT-Reconnect nach dem Zeitsprung
    run(3000);
    CHECK(sawUpdate, "Auto: nach 10 min neuer Versuch");
    fakeOldFw = false;
    req("/api/link", HTTP_POST, R"({"action":"autoupd","on":false})");
    // Updates gingen nur an den Slave: Master selbst hat nicht neu gestartet
    sl.runUpdate(sd);
    run(3000);
  }
  // v3.1-Slave (gleiche Nummer, aber ohne Build-Kennung) -> gilt als veraltet, kann aber per Funk aktualisiert werden
  fakeV31 = true; run(2500);
  { std::string lj = req("/api/link", HTTP_GET, "");
    size_t p = lj.find("\"serial\":\"112233\"");
    std::string row = lj.substr(p, lj.find('}', p) - p);
    std::cout << "v3.1-Slave: " << row << "\n";
    CHECK(row.find("\"can_update\":true") != std::string::npos && row.find("\"outdated\":true") != std::string::npos, "v3.1-Slave: veraltet + per Funk aktualisierbar"); }
  fakeV31 = false; run(2500);
  { std::string lj = req("/api/link", HTTP_GET, "");
    size_t p = lj.find("\"serial\":\"112233\"");
    std::string row = lj.substr(p, lj.find('}', p) - p);
    CHECK(row.find("\"outdated\":false") != std::string::npos && row.find("\"build\":") != std::string::npos, "gleicher Build -> aktuell, Build-Zeit sichtbar");
    CHECK(row.find("\"chip\":\"ESP32-C6\"") != std::string::npos, "Slave meldet seinen Chip"); }
  // Slave mit anderem Chip (XIAO ESP32-S3 an einem C6-Master): sichtbar, aber keine Firmware vom Master
  auto slRow = [] { std::string lj = req("/api/link", HTTP_GET, ""); size_t p = lj.find("\"serial\":\"112233\"");
                    return lj.substr(p, lj.find('}', p) - p); };
  sl.myMcu = MCU_ESP32S3; run(2500);
  { std::string row = slRow();
    std::cout << "S3-Slave: " << row << "\n";
    CHECK(row.find("\"chip\":\"ESP32-S3\"") != std::string::npos && row.find("\"can_update\":true") != std::string::npos &&
          row.find("\"via\":\"github\"") != std::string::npos, "S3-Slave (ab 3.23): Chip sichtbar, Update online ueber GitHub");
    CHECK(row.find("\"outdated\":false") != std::string::npos, "S3-Slave mit gleicher Version gilt als aktuell (anderer Build ist normal)");
    fakeNewFw = true; run(2500);                       // abweichende Version -> veraltet
    sawUpdate = sawUpdNet = false;
    std::string r = req("/api/link", HTTP_POST, R"({"action":"update","serial":"112233"})");
    std::cout << r << "\n";
    run(300);
    CHECK(r.find("\"ok\":true") != std::string::npos && sawUpdNet && !sawUpdate, "Master schickt dem S3-Slave \"hol dir die Version von GitHub\" statt der eigenen Firmware");
    CHECK(std::string(sl.takeNetUpdate().c_str()) == FW_VERSION, "Slave bekommt die Version des Masters");
    sl.netUpdateFailed(OUPD_NO_RELEASE); run(4500);
    row = slRow();
    std::cout << "nach Fehler: " << row << "\n";
    CHECK(row.find("\"upd\":\"failed\"") != std::string::npos && row.find("kein Release") != std::string::npos, "Fehler des Slaves (kein Release) kommt beim Master an");
    fakeNewFw = false; fakeOldFw = true; run(2500);
    row = slRow();
    CHECK(row.find("\"can_update\":false") != std::string::npos, "S3-Slave mit alter Firmware (vor 3.23): kein Online-Update");
    r = req("/api/link", HTTP_POST, R"({"action":"update","serial":"112233"})");
    std::cout << r << "\n";
    CHECK(r.find("\"ok\":false") != std::string::npos && r.find("ESP32-S3") != std::string::npos, "Update an alten S3-Slave abgelehnt, Meldung nennt den Chip");
    row = slRow();
    CHECK(row.find("\"outdated\":true") != std::string::npos && row.find("\"can_update\":false") != std::string::npos,
          "S3-Slave mit alter Version: veraltet, aber nicht per Funk");
    std::string ua = req("/api/link", HTTP_POST, R"({"action":"update_all"})");
    std::cout << ua << "\n";
    sawUpdate = false; run(3000);
    CHECK(!sawUpdate && slRow().find("\"upd\":\"queued\"") == std::string::npos && slRow().find("\"upd\":\"running\"") == std::string::npos, "\"alle aktualisieren\" laesst den S3-Slave aus");
    fakeOldFw = false; }
  sl.myMcu = MCU_ESP32C6;
  fakeV321 = true; run(2500);
  { std::string row = slRow();
    CHECK(row.find("\"chip\":\"ESP32-C6\"") != std::string::npos && row.find("\"can_update\":true") != std::string::npos,
          "v3.21-Slave ohne Chip-Kennung gilt als C6 und bleibt per Funk aktualisierbar"); }
  fakeV321 = false; run(2500);
  // Antworten fuer den Browser-Test ablegen
  {
    auto dump = [](const char* f, const std::string& d) { FILE* fp = fopen(f, "w"); fwrite(d.data(), 1, d.size(), fp); fclose(fp); };
    system("mkdir -p /tmp/ui");
    sl2.unpair(); req("/api/link", HTTP_POST, R"({"action":"add","serial":"445566","name":"Unten"})");
    run(3000);
    dump("/tmp/ui/state.json", req("/api/state", HTTP_GET, ""));
    dump("/tmp/ui/link.json", req("/api/link", HTTP_GET, ""));
    dump("/tmp/ui/scenes.json", req("/api/scenes", HTTP_GET, ""));
    dump("/tmp/ui/frame.txt", req("/api/frame", HTTP_GET, "", {{"zone", "all"}}));
    dump("/tmp/ui/services.json", req("/api/services", HTTP_GET, ""));
    dump("/tmp/ui/settings.json", req("/api/settings", HTTP_GET, ""));
    dump("/tmp/ui/schedule.json", req("/api/schedule", HTTP_GET, ""));
    dump("/tmp/ui/icons.json", req("/api/icons", HTTP_GET, ""));
    dump("/tmp/ui/hw.json", req("/api/hw", HTTP_GET, ""));
    req("/api/ui", HTTP_POST, R"({"bg":true,"blur":2,"change":60})");
    dump("/tmp/ui/ui.json", req("/api/ui", HTTP_GET, ""));
    dump("/tmp/ui/beep.json", req("/api/beep", HTTP_GET, ""));
    { EnvReading er; er.chip = CHIP_BME680; er.hasT = er.hasH = er.hasP = er.hasG = true; er.t = 29.7; er.h = 38; er.p = 991.2; er.g = 143000;
      rack.input("112233", er, millis()); er.chip = CHIP_BME280; er.hasG = false; er.t = 24.1; rack.input("A1B2C3", er, millis()); }
    dump("/tmp/ui/rack.json", req("/api/rack", HTTP_GET, ""));
    dump("/tmp/ui/sensor.json", req("/api/sensor", HTTP_GET, ""));
    JsonDocument d; sl.stateJson(d.to<JsonObject>(), millis()); std::string ss; serializeJson(d, ss);
    dump("/tmp/ui/link_slave.json", ss);
    {                                                // Oberflaeche im Klartext aus web/ (das Geraet liefert sie gzip-gepackt)
      std::string dir = __FILE__;
      dir = dir.substr(0, dir.find_last_of('/') + 1) + "../web/";
      for (const char* n : {"index.html", "settings.html", "values.html", "app.css", "app.js"}) {
        std::ifstream f(dir + n, std::ios::binary);
        dump((std::string("/tmp/ui/") + n).c_str(), std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>()));
      }
    }
  }
  std::cout << "Pakete gesamt: " << pktCount << ", tx=" << verbund.txCount << " err=" << verbund.txErr << "\n";
  std::cout << (fails ? "FEHLER: " : "ALLES OK ") << fails << "\n";
  return fails ? 1 : 0;
}
