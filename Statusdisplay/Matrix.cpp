// Matrix.cpp - siehe Matrix.h und docs/matrix-sync.md
#include "Matrix.h"
#include "Display.h"
#include "Net.h"
#include "config.h"
#include <WiFi.h>
#include <WiFiUdp.h>
#include <Preferences.h>
#include <sys/time.h>

static WiFiUDP udp;
static const IPAddress MX_GROUP(239, 255, 77, 1);

// ------------------------------------------------------------------ Rechenvorschrift
uint32_t mx_mix(uint32_t x) {
  x ^= x >> 16; x *= 0x7feb352dU;
  x ^= x >> 15; x *= 0x846ca68bU;
  x ^= x >> 16; return x;
}

uint32_t mx_hash(uint32_t seed, uint32_t c, uint32_t n, uint32_t j) {
  uint32_t h = mx_mix(seed ^ 0x9E3779B9U);
  h = mx_mix(h ^ c);
  h = mx_mix(h ^ n);
  return mx_mix(h ^ j);
}

static uint32_t vMin(const MxRun& r) {
  uint32_t v = 600UL * r.spd / 100;
  return v ? v : 1;
}

static int32_t endT(const MxRun& r) {                    // ab hier keine neuen Tropfen
  if (r.stopping) return (int32_t)r.stopT;
  return r.dur ? (int32_t)(r.dur * 1000UL) : INT32_MAX;
}

// Schweif auf einfarbigen LEDs: Kopf, eine Luecke, halber Schweif durchgehend, Rest gepunktet
static inline bool lit(int k, int L) {
  return k == 0 || (k >= 2 && (k < L / 2 || (k % 2) == 0));
}

void mxDraw(Display& d, const MxRun& r, const MxRack& k, uint32_t now) {
  int32_t t = r.t(now);
  if (!r.active || t < 0) return;
  const int H = k.H();
  const int32_t tmax = (int32_t)((uint32_t)(H + 16) * 100000UL / vMin(r));
  const int32_t eT = endT(r);
  const int x0 = k.x0(), y0 = k.y0();
  const int32_t nTo = t / MX_P_MS;
  const int32_t nFrom = t > tmax ? (t - tmax) / MX_P_MS : 0;
  for (int lc = 0; lc < k.w && lc < d.W; lc++) {
    uint32_t c = x0 + lc;
    for (int32_t n = nFrom; n <= nTo; n++) {
      if (mx_hash(r.seed, c, n, 0) % 100 >= r.dens) continue;
      int32_t s = n * MX_P_MS + (int32_t)(mx_hash(r.seed, c, n, 1) % MX_P_MS);
      if (s > t || s >= eT) continue;
      uint32_t v = (600 + mx_hash(r.seed, c, n, 2) % 1000) * r.spd / 100;
      int L = 4 + mx_hash(r.seed, c, n, 3) % 12;
      int32_t y = (int32_t)((int64_t)(t - s) * v / 100000);
      if (y - L >= H) continue;                           // ganz unten raus
      for (int q = 0; q < L; q++) {
        int ry = y - q;
        if (ry < y0) break;                               // weiter oben: nicht mehr unser Display
        if (ry > y0 + 7) continue;
        if (lit(q, L)) d.pixel(lc, ry - y0);
      }
    }
  }
}

bool mxFinished(const MxRun& r, const MxRack& k, uint32_t now) {
  if (!r.active) return true;
  int32_t eT = endT(r);
  if (eT == INT32_MAX) return false;
  int32_t t = r.t(now);
  int32_t fall = (int32_t)((uint32_t)(k.H() + 16) * 100000UL / vMin(r));   // so lange braucht der langsamste Tropfen
  if (r.stopping && r.fade < fall) fall = r.fade;
  return t >= eT + fall;
}

bool mxVisible(const MxRun& r, const MxRack& k, uint32_t now) {
  return r.active && r.t(now) >= 0 && !mxFinished(r, k, now);
}

uint8_t mxBoost(uint8_t lvl, uint32_t lvlT, uint32_t pkT, uint32_t now) {
  uint8_t b = 0;
  if (lvlT && now - lvlT < 400) b = lvl * 4 / 255;        // Pegel: bis +4 Stufen
  if (pkT && now - pkT < 120) b += 4;                     // Taktschlag: kurz aufblitzen
  return b;
}

static int64_t unixMs() {
  struct timeval tv;
  gettimeofday(&tv, nullptr);
  return (int64_t)tv.tv_sec * 1000 + tv.tv_usec / 1000;
}

// ------------------------------------------------------------------ Einstellungen
void Matrix::begin() { load(); }

void Matrix::load() {
  Preferences p;
  if (!p.begin("mx", true)) return;
  on = p.getBool("on", true);
  net = p.getString("net", "");
  bcast = p.getBool("bc", false);
  gap = constrain((int)p.getUChar("gap", 2), 0, 8);
  hello = p.getBool("hello", true);
  group = p.getString("grp", "rack");
  defDur = p.getUShort("dur", 60);
  defSpd = constrain((int)p.getUShort("spd", 100), 25, 400);
  defDens = constrain((int)p.getUChar("dens", 60), 1, 100);
  p.end();
}

void Matrix::save() {
  Preferences p;
  p.begin("mx", false);
  p.putBool("on", on);
  p.putString("net", net);
  p.putBool("bc", bcast);
  p.putUChar("gap", gap);
  p.putBool("hello", hello);
  p.putString("grp", group);
  p.putUShort("dur", defDur);
  p.putUShort("spd", defSpd);
  p.putUChar("dens", defDens);
  p.end();
}

// ------------------------------------------------------------------ Netz
void Matrix::udpOpen() {
  udp.stop();
  udpUp = bcast ? udp.begin(MX_PORT) : udp.beginMulticast(MX_GROUP, MX_PORT);
  udpBcast = bcast;
  helloT = 0;
  Serial.printf("[matrix] UDP %s %s:%d\n", udpUp ? "offen" : "FEHLER", bcast ? "Broadcast" : "239.255.77.1", MX_PORT);
}

void Matrix::sendNow(const String& msg) {
  if (!udpUp) return;
  IPAddress ip = bcast ? WiFi.broadcastIP() : MX_GROUP;
  udp.beginPacket(ip, MX_PORT);
  udp.write((const uint8_t*)msg.c_str(), msg.length());
  udp.endPacket();
  txCount++;
}

void Matrix::send3(const String& msg, uint32_t now) {
  handle(msg.c_str(), msg.length(), "", now);             // auf das eigene Paket wie auf ein fremdes reagieren
  for (int i = 0; i < 3; i++) outq.push_back({msg, now + i * 150});
}

String Matrix::baseJson(const char* cmd) const {
  String s = String("{\"p\":\"mx\",\"v\":1,\"cmd\":\"") + cmd + "\"";
  if (net.length()) {
    JsonDocument d;
    d.set(net);
    String q;
    serializeJson(d, q);
    s += ",\"net\":" + q;
  }
  return s;
}

void Matrix::sendHello() {
  JsonDocument d;
  d["p"] = "mx";
  d["v"] = 1;
  d["cmd"] = "hello";
  if (net.length()) d["net"] = net;
  d["src"] = srcName ? srcName() : String("statusdisplay");
  d["kind"] = "statusdisplay";
  d["grp"] = group;
  d["ver"] = FW_VERSION;
  String s;
  serializeJson(d, s);
  sendNow(s);
}

bool Matrix::seen(char (*ring)[9], uint8_t& idx, const char* id) {
  for (int i = 0; i < 6; i++) if (!strcmp(ring[i], id)) return true;
  strncpy(ring[idx], id, 8);
  ring[idx][8] = 0;
  idx = (idx + 1) % 6;
  return false;
}

void Matrix::handle(const char* data, int len, const String& fromIp, uint32_t now) {
  if (len <= 0 || len > 512) { rxDrop++; return; }
  JsonDocument d;
  if (deserializeJson(d, data, len) != DeserializationError::Ok) { rxDrop++; return; }
  if (String(d["p"] | "") != "mx" || (d["v"] | 0) != 1) { rxDrop++; return; }
  String pn = d["net"] | "";
  if (pn != net) { rxDrop++; return; }                    // anderer Netzname (oder wir haben einen, das Paket nicht)
  rxCount++;
  String cmd = d["cmd"] | "";
  if (cmd == "hello") {
    String src = d["src"] | "";
    if (!src.length()) return;
    MxPeer* p = nullptr;
    for (auto& x : peers) if (x.src == src) p = &x;
    if (!p) {
      if (peers.size() >= 16) return;
      peers.push_back(MxPeer());
      p = &peers.back();
      p->src = src;
    }
    p->kind = d["kind"] | "";
    p->grp = d["grp"] | "";
    p->ver = d["ver"] | "";
    p->ip = fromIp;
    p->seen = now ? now : 1;
    return;
  }
  const char* id = d["id"] | "";
  if (!id[0] || strlen(id) > 8) return;
  if (cmd == "start") {
    if (!on || seen(seenStart, seenStartI, id)) return;
    String grp = d["grp"] | "*";
    if (grp != "*" && grp != group) return;
    int64_t t0 = d["t0"] | (int64_t)0;
    uint32_t dur = d["dur"] | 60;
    if (dur > 86400) dur = 86400;
    int32_t t = -500;                                     // ohne Uhrzeit: in 0,5 s nach eigener Uhr
    if (timeValid() && t0 > 0) {
      int64_t dt = unixMs() - t0;
      if (dur && dt > (int64_t)dur * 1000) return;        // schon vorbei
      if (dt < -60000) dt = -500;                         // Uhren weit auseinander: nicht ewig warten
      if (dt > 86400000LL) return;
      t = (int32_t)dt;
    }
    run = MxRun();
    run.active = true;
    strncpy(run.id, id, 8);
    run.start = now - t;
    run.dur = dur;
    run.seed = d["seed"] | 0u;
    run.spd = constrain((int)(d["spd"] | 100), 25, 400);
    run.dens = constrain((int)(d["dens"] | 60), 1, 100);
    runSrc = d["src"] | "";
    lvl = 0; lvlT = pkT = 0;
    rev++;
    Serial.printf("[matrix] Start %s von %s: %u s, Tempo %u %%, Dichte %u %%\n", run.id, runSrc.c_str(), (unsigned)run.dur, run.spd, run.dens);
    if (onRun) onRun(true);
  } else if (cmd == "stop") {
    if (strcmp(id, "*") && strcmp(id, run.id)) return;    // fremder Durchlauf
    if (seen(seenStop, seenStopI, id)) return;
    if (!run.active || run.stopping) return;
    int32_t t = run.t(now);
    if (t < 0) { run.active = false; rev++; if (onRun) onRun(false); return; }
    run.stopping = true;
    run.stopT = t;
    run.fade = constrain((int)(d["fade"] | 1000), 0, 10000);
    rev++;
    Serial.printf("[matrix] Stopp %s\n", run.id);
    if (onRun) onRun(false);
  } else if (cmd == "beat") {
    if (!run.active || strcmp(id, run.id)) return;
    lvl = constrain((int)(d["lvl"] | 0), 0, 255);
    lvlT = now ? now : 1;
    if ((d["pk"] | 0) == 1) pkT = lvlT;
    rev++;
  }
}

void Matrix::loop(uint32_t now) {
  bool listen = on && (!canListen || canListen()) && WiFi.status() == WL_CONNECTED;
  if (!listen) {
    if (udpUp) { udp.stop(); udpUp = false; }
  } else if (!udpUp || udpBcast != bcast) {
    if (!tUdp || now - tUdp > 5000) { tUdp = now; udpOpen(); }
  }
  if (udpUp) {
    char buf[513];
    for (int i = 0; i < 8; i++) {
      int n = udp.parsePacket();
      if (n <= 0) break;
      if (n > 512) { rxDrop++; udp.read(buf, sizeof buf - 1); continue; }
      int r = udp.read(buf, n);
      buf[r] = 0;
      handle(buf, r, udp.remoteIP().toString(), now);
    }
  }
  for (size_t i = 0; i < outq.size();) {
    if ((int32_t)(now - outq[i].at) >= 0) {
      sendNow(outq[i].msg);
      outq.erase(outq.begin() + i);
    } else {
      i++;
    }
  }
  if (udpUp && hello && (!helloT || now - helloT >= 60000)) {
    helloT = now ? now : 1;
    sendHello();
  }
  if (run.active && mxFinished(run, rack, now)) {
    bool wasStopping = run.stopping;
    run.active = false;
    rev++;
    Serial.printf("[matrix] %s zu Ende\n", run.id);
    if (!wasStopping && onRun) onRun(false);
  }
  for (size_t i = 0; i < peers.size();) {
    if (now - peers[i].seen > 180000) peers.erase(peers.begin() + i);
    else i++;
  }
}

// ------------------------------------------------------------------ Ausloesen
String Matrix::start(uint32_t dur, uint16_t spd, uint8_t dens, const String& grp) {
  if (!on) return "Matrix-Sync ist ausgeschaltet";
  if (!timeValid()) return "Uhrzeit noch nicht bekannt (NTP) - ohne sie laufen die Geraete nicht gleich";
  if (dur > 3600) return "Dauer: 0 (endlos) bis 3600 s";
  if (spd < 25 || spd > 400) return "Tempo: 25-400 %";
  if (dens < 1 || dens > 100) return "Dichte: 1-100 %";
  if (grp != "*" && grp != group) return "Gruppe: * oder " + group;
  char id[9];
  snprintf(id, sizeof id, "%08lx", (unsigned long)(((uint32_t)random(0x10000) << 16) ^ (uint32_t)random(0x10000) ^ millis()));
  uint32_t seed = ((uint32_t)random(0x10000) << 16) | (uint32_t)random(0x10000);
  JsonDocument d;
  d["p"] = "mx";
  d["v"] = 1;
  d["cmd"] = "start";
  if (net.length()) d["net"] = net;
  d["id"] = id;
  d["t0"] = unixMs() + 500;
  d["dur"] = dur;
  d["seed"] = seed;
  d["spd"] = spd;
  d["dens"] = dens;
  d["col"] = "#00ff41";
  d["txt"] = "";
  d["grp"] = grp;
  d["src"] = srcName ? srcName() : String("statusdisplay");
  String s;
  serializeJson(d, s);
  send3(s, millis());
  return "";
}

String Matrix::stop(uint16_t fade) {
  if (!run.active || run.stopping) return "es regnet gerade nicht";
  String s = baseJson("stop") + ",\"id\":\"" + run.id + "\",\"fade\":" + String(fade) + "}";
  send3(s, millis());
  return "";
}

String Matrix::configure(JsonVariantConst d) {
  String act = d["action"] | "";
  if (act == "start") {
    uint32_t dur = d["dur"] | (uint32_t)defDur;
    uint16_t spd = d["spd"] | defSpd;
    uint8_t dens = d["dens"] | defDens;
    return start(dur, spd, dens, d["grp"] | "*");
  }
  if (act == "stop") return stop(d["fade"] | 1000);
  bool nOn = d["enabled"] | on, nBc = d["broadcast"] | bcast, nHello = d["hello"] | hello;
  String nNet = d["net"] | net.c_str(), nGrp = d["group"] | group.c_str();
  nNet.trim();
  nGrp.trim();
  int nGap = d["gap"] | (int)gap, nDur = d["dur"] | (int)defDur, nSpd = d["spd"] | (int)defSpd, nDens = d["dens"] | (int)defDens;
  if (nNet.length() > 16 || nGrp.length() > 16) return "Netzname/Gruppe: max. 16 Zeichen";
  if (!nGrp.length() || nGrp == "*") return "Gruppe darf nicht leer oder * sein";
  if (nGap < 0 || nGap > 8) return "Luecke: 0-8 Zeilen";
  if (nDur < 0 || nDur > 3600 || nSpd < 25 || nSpd > 400 || nDens < 1 || nDens > 100) return "Dauer 0-3600 s, Tempo 25-400 %, Dichte 1-100 %";
  on = nOn; bcast = nBc; hello = nHello; net = nNet; group = nGrp;
  gap = nGap; defDur = nDur; defSpd = nSpd; defDens = nDens;
  save();
  tUdp = 0;
  Serial.printf("[matrix] %s, %s, Netz \"%s\", Gruppe %s, Luecke %u\n", on ? "an" : "aus", bcast ? "Broadcast" : "Multicast", net.c_str(), group.c_str(), gap);
  return "";
}

void Matrix::stateJson(JsonObject o, uint32_t now) const {
  o["enabled"] = on;
  o["net"] = net;
  o["broadcast"] = bcast;
  o["gap"] = gap;
  o["hello"] = hello;
  o["group"] = group;
  o["dur"] = defDur;
  o["spd"] = defSpd;
  o["dens"] = defDens;
  o["listening"] = udpUp;
  o["time_ok"] = timeValid();
  o["rx"] = rxCount;
  o["tx"] = txCount;
  o["rx_drop"] = rxDrop;
  o["active"] = run.active && !run.stopping;
  o["visible"] = visible(now);
  if (run.active) {
    JsonObject r = o["run"].to<JsonObject>();
    r["id"] = run.id;
    r["src"] = runSrc;
    r["t"] = run.t(now);
    r["dur"] = run.dur;
    r["spd"] = run.spd;
    r["dens"] = run.dens;
    r["stopping"] = run.stopping;
  }
  JsonObject k = o["rack"].to<JsonObject>();
  k["idx"] = rack.idx;
  k["n"] = rack.n;
  k["W"] = rack.W;
  k["H"] = rack.H();
  k["w"] = rack.w;
  k["gap"] = rack.gap;
  JsonArray a = o["peers"].to<JsonArray>();
  for (auto& p : peers) {
    JsonObject x = a.add<JsonObject>();
    x["src"] = p.src;
    x["kind"] = p.kind;
    x["grp"] = p.grp;
    x["ver"] = p.ver;
    if (p.ip.length()) x["ip"] = p.ip;
    x["ago"] = (now - p.seen) / 1000;
  }
}
