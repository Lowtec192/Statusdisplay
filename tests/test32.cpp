// Matrix-Sync (digitaler Regen): Rechenvorschrift gegen eigene Referenz, Rack, UDP start/stop/beat/hello,
// Vorrang (Timer, Stoerung), Slave im Rack ueber ESP-NOW
#include "../Statusdisplay/Statusdisplay.ino"
#include "../Statusdisplay/Web.cpp"
#include "Preferences.h"
#include "WiFiUdp.h"
#include "esp_now.h"
#include <iostream>
#include <sys/time.h>

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { fails++; std::cout << "FEHLER: " << msg << "\n"; } else std::cout << "ok: " << msg << "\n"; } while (0)
static const uint8_t MMAC[6] = {0x24, 0x58, 0x7C, 0xA1, 0xB2, 0xC3};
static const uint8_t SMAC[6] = {0x24, 0x58, 0x7C, 0x11, 0x22, 0x33};
static Link sl;

static std::string req(const char* path, HTTPMethod method, const std::string& body) {
  server.argv.clear(); server.authOk = true;
  if (body.size()) server.argv["plain"] = body;
  server.find(path, method)->fn();
  return server.body;
}
static bool ok(const std::string& r) { return r.find("\"ok\":true") != std::string::npos; }
static bool slaveOn = false;
static void deliver() {
  for (auto& p : g_air) {
    bool bc = memcmp(p.to, "\xFF\xFF\xFF\xFF\xFF\xFF", 6) == 0;
    if (memcmp(p.from, MMAC, 6) != 0 && (bc || memcmp(p.to, MMAC, 6) == 0)) verbund.rx(p.from, p.data.data(), p.data.size(), -50);
    if (slaveOn && memcmp(p.from, SMAC, 6) != 0 && (bc || memcmp(p.to, SMAC, 6) == 0)) sl.rx(p.from, p.data.data(), p.data.size(), -60);
  }
  g_air.clear();
}
static void run(int ms) {
  for (int t = 0; t < ms; t += 5) {
    if (t % 4000 == 0) WiFiClient::inbox = std::string("\xD0\x00", 2);
    loop(); deliver();
    if (slaveOn) { memcpy(g_nowSelf, SMAC, 6); sl.loop(millis()); memcpy(g_nowSelf, MMAC, 6); deliver(); }
    delay(3);
  }
}
static int64_t unixMs() { struct timeval tv; gettimeofday(&tv, nullptr); return (int64_t)tv.tv_sec * 1000 + tv.tv_usec / 1000; }
static void inject(const std::string& js, const char* ip = "192.168.1.77") {
  UdpPkt p; int a, b, c, d; sscanf(ip, "%d.%d.%d.%d", &a, &b, &c, &d); p.ip = IPAddress(a, b, c, d); p.port = MX_PORT; p.data = js;
  g_udpIn.push_back(p);
}
static int countOut(const char* cmd) {
  int n = 0;
  for (auto& p : g_udpOut) if (p.data.find(std::string("\"cmd\":\"") + cmd + "\"") != std::string::npos) n++;
  return n;
}
static std::string screen() { JsonDocument d; deserializeJson(d, req("/api/state", HTTP_GET, "")); return d["app"]["screen"] | ""; }
static int litCount(Display& d) { int n = 0; for (int x = 0; x < d.W; x++) for (int y = 0; y < 8; y++) n += d.getPixel(x, y); return n; }

// ------------------------------------------------------------ Referenz: Rechenvorschrift aus docs/matrix-sync.md,
// absichtlich unabhaengig von Matrix.cpp geschrieben (ganze Flaeche, 1 = Zelle leuchtet)
static uint32_t rmix(uint32_t x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return x; }
static uint32_t rhash(uint32_t s, uint32_t c, uint32_t n, uint32_t j) { uint32_t h = rmix(s ^ 0x9E3779B9U); h = rmix(h ^ c); h = rmix(h ^ n); return rmix(h ^ j); }
static bool rlit(int k, int L) { return k == 0 || (k >= 2 && (k < L / 2 || k % 2 == 0)); }   // Schweifmuster des Statusdisplays
static std::vector<std::vector<int>> refArea(uint32_t seed, int spd, int dens, int64_t endMs, int64_t t, int W, int H) {
  std::vector<std::vector<int>> a(H, std::vector<int>(W, 0));
  for (int c = 0; c < W; c++)
    for (int64_t n = 0; n <= t / 400; n++) {                   // alle Fenster (die Referenz spart nichts ein)
      if (rhash(seed, c, n, 0) % 100 >= (uint32_t)dens) continue;
      int64_t s = n * 400 + rhash(seed, c, n, 1) % 400;
      if (s > t || s >= endMs) continue;
      int64_t v = (600 + rhash(seed, c, n, 2) % 1000) * spd / 100;
      int L = 4 + rhash(seed, c, n, 3) % 12;
      int64_t y = (t - s) * v / 100000;
      if (y < 0 || y - L >= H) continue;
      for (int k = 0; k < L; k++) { int64_t ry = y - k; if (ry >= 0 && ry < H && rlit(k, L)) a[ry][c] = 1; }
    }
  return a;
}
static int cmpRack(const MxRun& r, const MxRack& k, uint32_t now, Display& d, std::string* why = nullptr) {
  int64_t endMs = r.stopping ? r.stopT : (r.dur ? (int64_t)r.dur * 1000 : INT64_MAX);
  auto a = refArea(r.seed, r.spd, r.dens, endMs, r.t(now), k.W, k.H());
  int bad = 0;
  for (int x = 0; x < k.w; x++)
    for (int y = 0; y < 8; y++)
      if (d.getPixel(x, y) != a[k.y0() + y][k.x0() + x]) { bad++; if (why && bad == 1) *why = "x=" + std::to_string(x) + " y=" + std::to_string(y); }
  return bad;
}

int main() {
  // ============================================================ Rechenvorschrift
  CHECK(mx_hash(1, 2, 3, 4) == 2399904952u && mx_hash(2864434397u, 31, 1000, 3) == 2757036628u, "Pruefwerte des Hash aus dem Protokoll");
  {
    MxRun r; r.active = true; r.seed = 2864434397u; r.spd = 100; r.dens = 60; r.dur = 0;
    MxRack k; k.n = 1; k.W = 96; k.w = 96;
    Display d(12);
    int badAll = 0, lit = 0;
    for (int t : {0, 1, 399, 400, 777, 5000, 12345, 60000, 3600000}) {
      d.clear(); r.start = 100000 - t; mxDraw(d, r, k, 100000);
      std::string why; int b = cmpRack(r, k, 100000, d, &why); badAll += b; lit += litCount(d);
      if (b) std::cout << "  t=" << t << ": " << b << " Abweichungen, erste bei " << why << "\n";
    }
    CHECK(badAll == 0 && lit > 100, "Einzelgeraet: Pixel genau wie die Referenz (9 Zeitpunkte, auch nach 1 h)");
    r.spd = 400; r.dens = 100; d.clear(); r.start = 0; mxDraw(d, r, k, 9000);
    int b4 = cmpRack(r, k, 9000, d);
    r.spd = 25; r.dens = 1; d.clear(); mxDraw(d, r, k, 9000);
    CHECK(b4 == 0 && cmpRack(r, k, 9000, d) == 0, "Tempo 400 %/Dichte 100 % und Tempo 25 %/Dichte 1 % wie die Referenz");
  }
  {
    // Rack: Master 12 Module, Slave 1 mit 8 Modulen (mittig), Slave 2 mit 12; Luecke 2 -> H = 28
    MxRun r; r.active = true; r.seed = 4711; r.spd = 150; r.dens = 80; r.start = 0;
    int mods[3] = {12, 8, 12};
    int bad = 0, litS = 0;
    for (int i = 0; i < 3; i++) {
      MxRack k; k.idx = i; k.n = 3; k.gap = 2; k.W = 96; k.w = mods[i] * 8;
      Display d(mods[i]);
      for (int t : {1500, 3000, 4444}) { d.clear(); mxDraw(d, r, k, t); bad += cmpRack(r, k, t, d); if (i == 2) litS += litCount(d); }
    }
    MxRack k1; k1.idx = 1; k1.n = 3; k1.gap = 2; k1.W = 96; k1.w = 64;
    CHECK(k1.H() == 28 && k1.y0() == 10 && k1.x0() == 16, "Rack: H = 3*8 + 2*2, Slave 1 bei y0 = 10, schmaler mittig x0 = 16");
    CHECK(bad == 0 && litS > 0, "Rack: jedes Display zeigt genau seinen Ausschnitt der gemeinsamen Flaeche");
  }
  {
    // Ende: dur = 3 s -> ab 3000 ms keine neuen Tropfen; fertig nach dem langsamsten Fall (H+16)*100000/600 = 4000 ms
    MxRun r; r.active = true; r.seed = 1; r.dur = 3; r.start = 0;
    MxRack k;
    CHECK(!mxFinished(r, k, 6999) && mxFinished(r, k, 7000), "dur 3 s: fertig, wenn der langsamste Tropfen raus ist (7,0 s)");
    r.dur = 0; r.stopping = true; r.stopT = 2000; r.fade = 1000;
    CHECK(!mxFinished(r, k, 2999) && mxFinished(r, k, 3000), "Stopp mit fade 1000: nach 1 s vorbei");
    Display d(12); d.clear(); mxDraw(d, r, k, 2500);
    CHECK(cmpRack(r, k, 2500, d) == 0, "nach dem Stopp: keine neuen Tropfen, laufende fallen weiter");
  }

  // ============================================================ Geraet
  WiFiClient::inbox = std::string("\x20\x02\x00\x00", 4);
  g_nvs["net/ssid"] = "Lowies Bude";
  g_nvs["link/role"] = "1";                          // Master (noch ohne Slaves)
  memcpy(g_nowSelf, MMAC, 6);
  setup();
  run(400);
  CHECK(g_udpBegins == 1 && g_udpGroup == "239.255.77.1", "hoert auf Multicast 239.255.77.1:7701");
  CHECK(countOut("hello") == 1, "hello nach dem Start");
  std::string hello; for (auto& p : g_udpOut) if (p.data.find("hello") != std::string::npos) hello = p.data;
  std::cout << hello << "\n";
  CHECK(hello.find("\"kind\":\"statusdisplay\"") != std::string::npos && hello.find("\"grp\":\"rack\"") != std::string::npos &&
        hello.find("\"ver\":\"" FW_VERSION "\"") != std::string::npos, "hello: kind, grp, ver");
  CHECK(g_udpOut[0].ip.toString() == "239.255.77.1" && g_udpOut[0].port == 7701, "gesendet an 239.255.77.1:7701");
  std::string base = screen();

  // fremder Start ueber UDP, t0 = in 0,5 s
  int64_t t0 = unixMs() + 500;
  std::string st = "{\"p\":\"mx\",\"v\":1,\"cmd\":\"start\",\"id\":\"7f3a91c2\",\"t0\":" + std::to_string(t0) +
                   ",\"dur\":20,\"seed\":2864434397,\"spd\":100,\"dens\":60,\"col\":\"#00ff41\",\"txt\":\"Hallo\",\"grp\":\"*\",\"src\":\"bedienteil\"}";
  inject(st);
  run(50);
  CHECK(mx.run.active && !strcmp(mx.run.id, "7f3a91c2") && mx.run.dur == 20 && !mx.visible(millis()), "start empfangen, wartet bis t0");
  CHECK(screen() != "matrix", "vor t0 normale Anzeige");
  run(600);
  CHECK(mx.visible(millis()) && screen() == "matrix", "ab t0: Regen");
  CHECK(litCount(disp) > 10, "Display zeigt fallende Punkte");
  uint32_t start0 = mx.run.start;
  inject(st); inject(st); run(50);
  CHECK(mx.run.start == start0, "Wiederholungen (gleiche id) aendern nichts");
  // Mitten im Durchlauf: Pixel genau wie die Referenz
  { Display d(12); uint32_t now = millis(); d.clear(); mxDraw(d, mx.run, mx.rack, now); CHECK(cmpRack(mx.run, mx.rack, now, d) == 0, "laufender Regen = Referenz"); }
  // Stopp fremder id ignoriert, richtige id stoppt
  inject("{\"p\":\"mx\",\"v\":1,\"cmd\":\"stop\",\"id\":\"deadbeef\"}");
  run(50);
  CHECK(!mx.run.stopping, "Stopp mit fremder id ignoriert");
  inject("{\"p\":\"mx\",\"v\":1,\"cmd\":\"stop\",\"id\":\"7f3a91c2\",\"fade\":500}");
  run(50);
  CHECK(mx.run.stopping, "Stopp empfangen");
  run(600);
  CHECK(!mx.visible(millis()) && screen() == base, "nach fade 500 ms: normale Anzeige");

  // Filter: falsches p, falsche Version, anderer Netzname, andere Gruppe, schon vorbei
  int rx0 = mx.rxCount;
  inject("{\"p\":\"xx\",\"v\":1,\"cmd\":\"start\",\"id\":\"11111111\"}");
  inject("{\"p\":\"mx\",\"v\":2,\"cmd\":\"start\",\"id\":\"22222222\"}");
  inject("{\"p\":\"mx\",\"v\":1,\"net\":\"test\",\"cmd\":\"start\",\"id\":\"33333333\",\"t0\":" + std::to_string(unixMs()) + "}");
  inject("{\"p\":\"mx\",\"v\":1,\"cmd\":\"start\",\"id\":\"44444444\",\"grp\":\"kueche\",\"t0\":" + std::to_string(unixMs()) + "}");
  inject("{\"p\":\"mx\",\"v\":1,\"cmd\":\"start\",\"id\":\"55555555\",\"dur\":10,\"t0\":" + std::to_string(unixMs() - 20000) + "}");
  inject("kein json");
  run(50);
  CHECK(!mx.run.active && mx.rxCount == rx0 + 2 && mx.rxDrop >= 4, "verworfen: fremdes p, v 2, Netzname, Gruppe kueche, schon vorbei, kein JSON");
  // Gruppe rack wird angenommen; spaeter Einstieg mitten im Durchlauf
  inject("{\"p\":\"mx\",\"v\":1,\"cmd\":\"start\",\"id\":\"66666666\",\"grp\":\"rack\",\"dur\":0,\"seed\":5,\"t0\":" + std::to_string(unixMs() - 7000) + "}");
  run(30);
  CHECK(mx.run.active && mx.run.t(millis()) >= 7000 && mx.run.t(millis()) < 7200 && mx.visible(millis()), "grp rack angenommen, Einstieg nach 7 s mitten im Durchlauf");
  inject("{\"p\":\"mx\",\"v\":1,\"cmd\":\"stop\",\"id\":\"*\",\"fade\":0}");
  run(30);
  CHECK(!mx.visible(millis()), "Stopp id * mit fade 0: sofort aus");

  // Netzname eingestellt: nur noch Pakete mit genau diesem Namen
  CHECK(ok(req("/api/matrix", HTTP_POST, R"({"net":"wohnzimmer"})")), "Netzname gesetzt");
  inject("{\"p\":\"mx\",\"v\":1,\"cmd\":\"start\",\"id\":\"77777777\",\"t0\":" + std::to_string(unixMs()) + "}");
  run(30);
  CHECK(!mx.run.active, "ohne net: verworfen");
  inject("{\"p\":\"mx\",\"v\":1,\"net\":\"wohnzimmer\",\"cmd\":\"start\",\"id\":\"88888888\",\"t0\":" + std::to_string(unixMs()) + "}");
  run(30);
  CHECK(mx.run.active, "mit net wohnzimmer: angenommen");
  inject("{\"p\":\"mx\",\"v\":1,\"net\":\"wohnzimmer\",\"cmd\":\"stop\",\"id\":\"*\",\"fade\":0}");
  run(30);
  req("/api/matrix", HTTP_POST, R"({"net":""})");

  // selbst starten: Web-Knopf -> dreimal start, eigenes Paket wirkt sofort
  g_udpOut.clear();
  CHECK(!ok(req("/api/matrix", HTTP_POST, R"({"action":"start","spd":500})")), "Tempo 500 % abgelehnt");
  CHECK(ok(req("/api/matrix", HTTP_POST, R"({"action":"start","dur":30,"spd":120,"dens":70})")), "Start ueber /api/matrix");
  CHECK(mx.run.active && mx.run.dur == 30 && mx.run.spd == 120 && mx.run.dens == 70, "laeuft sofort (eigenes Paket)");
  run(400);
  CHECK(countOut("start") == 3, "start dreimal gesendet (0/150/300 ms)");
  std::string sp; for (auto& p : g_udpOut) if (p.data.find("\"start\"") != std::string::npos) sp = p.data;
  JsonDocument sj; deserializeJson(sj, sp);
  int64_t sent0 = sj["t0"].as<int64_t>();
  std::cout << sp << "\n";
  CHECK(sj["id"] == std::string(mx.run.id) && sj["src"] == std::string(settings.host.c_str()) && sj["grp"] == "*" &&
        sent0 > unixMs() - 2000 && sent0 < unixMs() + 600, "Paket: id, t0 = jetzt + 0,5 s, src = Hostname, grp *");
  uint32_t rv = mx.rev;
  inject(sp); run(30);                               // eigenes Paket kommt ueber Multicast zurueck
  CHECK(mx.rev == rv, "eigenes Paket per Loopback: ignoriert (gleiche id)");
  JsonDocument s1; deserializeJson(s1, req("/api/status", HTTP_GET, ""));
  CHECK(s1["matrix"]["active"] == true && s1["matrix"]["src"] == std::string(settings.host.c_str()), "/api/status: matrix aktiv");

  // beat: Helligkeit pulsiert
  run(200);                                          // eigenes t0 (jetzt + 0,5 s) abwarten
  CHECK(screen() == "matrix", "eigener Start: Regen ab t0");
  int b0 = disp.curBrightness();
  inject(std::string("{\"p\":\"mx\",\"v\":1,\"cmd\":\"beat\",\"id\":\"") + mx.run.id + "\",\"lvl\":255,\"pk\":1}");
  run(30);
  int b1 = disp.curBrightness();
  run(500);
  int b2 = disp.curBrightness();
  std::cout << "Helligkeit " << b0 << " -> " << b1 << " -> " << b2 << "\n";
  CHECK(b1 == std::min(15, b0 + 8) && b2 == b0, "beat: Pegel + Taktschlag heller, danach wieder normal");

  // Vorrang: Timer und Stoerung liegen ueber dem Regen
  req("/api/timer", HTTP_POST, R"({"min":1})");
  run(60);
  CHECK(screen() == "timer", "Timer vor dem Regen");
  req("/api/timer", HTTP_POST, R"({"action":"stop"})");
  run(60);
  CHECK(screen() == "matrix", "Timer weg: Regen geht weiter");
  req("/api/services", HTTP_POST, R"({"services":[{"key":"server","icon":"server","type":"state","page":1}]})");
  app.svcInput("server", "{\"s\":\"err\"}", "MQTT");
  run(1500);
  CHECK(alerts.pending() && screen() != "matrix", "offene Stoerung vor dem Regen");
  req("/api/beep", HTTP_POST, R"({"ack":true})");
  run(60);
  CHECK(screen() == "matrix", "quittiert: Regen geht weiter");
  { Display d(12); uint32_t now = millis(); d.clear(); mxDraw(d, mx.run, mx.rack, now); CHECK(cmpRack(mx.run, mx.rack, now, d) == 0, "wieder eingestiegen an der richtigen Stelle"); }

  // Stopp ueber MQTT
  g_udpOut.clear();
  app.onMessage("cmd/matrix", "stop");
  run(400);
  CHECK(countOut("stop") == 3 && mx.run.stopping, "MQTT cmd/matrix stop: dreimal stop gesendet");
  run(1200);
  CHECK(screen() != "matrix", "danach normale Anzeige");

  // hello anderer Geraete -> Teilnehmerliste
  inject("{\"p\":\"mx\",\"v\":1,\"cmd\":\"hello\",\"src\":\"bedienteil\",\"kind\":\"dspi\",\"grp\":\"\",\"ver\":\"1.4.0\"}", "192.168.1.30");
  run(30);
  JsonDocument ms; deserializeJson(ms, req("/api/matrix", HTTP_GET, ""));
  CHECK(ms["peers"][0]["src"] == "bedienteil" && ms["peers"][0]["ip"] == "192.168.1.30" && ms["peers"][0]["ver"] == "1.4.0", "hello: Teilnehmer mit IP und Version");
  g_udpOut.clear();
  run(61000);
  CHECK(countOut("hello") == 1, "hello jede Minute");

  // Broadcast statt Multicast
  CHECK(ok(req("/api/matrix", HTTP_POST, R"({"broadcast":true})")), "Broadcast eingestellt");
  g_udpOut.clear();
  run(6000);
  CHECK(g_udpGroup == "" && !g_udpOut.empty() && g_udpOut.back().ip.toString() == "192.168.1.255", "Broadcast an 192.168.1.255");
  req("/api/matrix", HTTP_POST, R"({"broadcast":false})");
  run(6000);
  CHECK(g_udpGroup == "239.255.77.1", "zurueck auf Multicast");
  CHECK(g_nvs.count("mx/bc") && g_nvs["mx/bc"] == "0", "Einstellungen im Flash (mx)");

  // ============================================================ Rack mit Slave
  slaveOn = true;
  sl.role = ROLE_SLAVE; sl.setMac(SMAC); memcpy(g_nowSelf, SMAC, 6); sl.begin(8); memcpy(g_nowSelf, MMAC, 6);
  run(2500);
  req("/api/link", HTTP_POST, R"({"action":"add","serial":"112233","name":"Unten"})");
  run(4000);
  CHECK(sl.master == "A1B2C3", "Slave (8 Module) gekoppelt");
  CHECK(mx.rack.n == 2 && mx.rack.W == 96 && mx.rack.idx == 0, "Rack: 2 Displays, W = 96");
  req("/api/matrix", HTTP_POST, R"({"action":"start","dur":0})");
  run(1500);
  uint32_t now = millis();
  CHECK(sl.slaveRaining(now), "Slave regnet (vom Master per ESP-NOW)");
  Display sd(8);
  sl.slaveDraw(sd, now);
  MxRack k1; k1.idx = 1; k1.n = 2; k1.gap = 2; k1.W = 96; k1.w = 64;
  std::string why;
  int bad = cmpRack(mx.run, k1, now, sd, &why);
  CHECK(bad == 0 && litCount(sd) > 0, "Slave zeichnet genau seinen Ausschnitt (unten, mittig)" + (bad ? " - erste Abweichung " + why : std::string("")));
  // Timer auf den Prio-Displays (alle) -> auch der Slave zeigt normal
  req("/api/timer", HTTP_POST, R"({"min":1})");
  run(300);
  CHECK(!sl.slaveRaining(millis()), "Timer: Slave unterbricht den Regen ebenfalls");
  req("/api/timer", HTTP_POST, R"({"action":"stop"})");
  run(300);
  CHECK(sl.slaveRaining(millis()), "danach regnet der Slave wieder");
  req("/api/matrix", HTTP_POST, R"({"action":"stop","fade":0})");
  run(300);
  CHECK(!sl.slaveRaining(millis()), "Stopp: Slave hoert auf");
  CHECK(!ok(req("/api/matrix", HTTP_POST, R"({"action":"start","dur":5,"grp":"kueche"})")), "Start fuer fremde Gruppe abgelehnt");

  std::cout << (fails ? "FEHLER " : "ALLES OK ") << fails << "\n";
  return fails ? 1 : 0;
}
