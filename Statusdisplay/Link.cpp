// Link.cpp - Verbund ueber ESP-NOW
#include "Link.h"
#include "OnlineUpdate.h"
#include "Beeper.h"
#include "Matrix.h"
#include <cstddef>
#include "Display.h"
#include "config.h"
#include <Preferences.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <esp_mac.h>
#include <esp_app_desc.h>
#include <HTTPClient.h>
#include <Update.h>
#if WDT_SEC
#include <esp_task_wdt.h>
#endif

Link verbund;

enum : uint8_t { T_BEACON = 1, T_PAIR = 2, T_UNPAIR = 3, T_FRAME = 4, T_TEXT = 5, T_IDENT = 6, T_UPDATE = 7, T_SENSOR = 8, T_BEEP = 9, T_UPDNET = 10, T_MATRIX = 11 };

#pragma pack(push, 1)
struct Hdr {
  uint8_t m0, m1;          // 'S','D'
  uint8_t ver;
  uint8_t type;
  uint32_t net;            // Hash des Netzschluessels (0 = keiner)
  uint8_t src[3];          // Seriennummer Absender
  uint8_t dst[3];          // Seriennummer Empfaenger (FF FF FF = alle)
  uint8_t seq;
};
// Neue Felder kommen immer HINTEN dazu: aeltere Geraete lesen nur, was sie kennen, und ignorieren den Rest.
// upd ab v3.1, build ab v3.2, led ab v3.14 (v3.7-v3.13 hatten led versehentlich VOR build), mcu (Chip) ab v3.22
struct BeaconBody { uint8_t modules; uint8_t owner[3]; int8_t rssi; char fw[8]; uint8_t upd; uint32_t build; char led; uint8_t mcu; };
static_assert(sizeof(BeaconBody) == 20 && offsetof(BeaconBody, build) == 14 && offsetof(BeaconBody, led) == 18 &&
              offsetof(BeaconBody, mcu) == 19, "Beacon-Layout");
static const int BEACON_V30 = 13;               // Laenge in v3.0 (ohne upd)
static const int BEACON_V31 = 14;               // Laenge in v3.1 (ohne build)
static const int BEACON_V32 = 18;               // Laenge in v3.2-v3.6 (ohne led)
static const int BEACON_V314 = 19;              // Laenge in v3.14-v3.21 (ohne chip)
struct UpdBody { uint8_t ip[4]; uint16_t port; uint32_t token; uint32_t size; char fw[8]; };
struct UpdNetBody { char fw[12]; };            // ab v3.23: "hol dir diese Version selbst von GitHub"
struct SensBody { uint8_t chip, flags; float t, h, p, g; };   // flags: Bit0 T, 1 H, 2 P, 3 Gas
struct PairBody { uint8_t force; };
struct FrameBody { uint8_t bright, flags, n; };                      // + n*8 Byte Bild
struct TextBody { uint8_t bright, flags, rep; uint32_t el; uint16_t speed; uint32_t hash; uint16_t total, off; uint8_t len; };
struct IdentBody { uint8_t sec; };
// ab v3.34: digitaler Regen. t = Laufzeit beim Senden (ms) -> der Slave braucht keine eigene Uhrzeit
struct MxBody {
  uint8_t flags;                                  // MXF_*
  uint8_t idx, n, gap, dens, bright, lvl, pk;
  uint16_t W, spd, fade, w;
  uint32_t seed, dur, stopT;
  int32_t t;
  char id[8];
};
enum : uint8_t { MXF_RAIN = 1, MXF_STOP = 2, MXF_ON = 4 };
#pragma pack(pop)

static const int MAX_PKT = 250;                 // ESP-NOW v1
static const int CHUNK = 200;                   // Textstueck je Paket
static const uint8_t BCAST[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
static const uint8_t ALL3[3] = {0xFF, 0xFF, 0xFF};
static const uint8_t F_ON = 1, F_BLINK = 2;


uint32_t linkHash(const String& s) {           // FNV-1a
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < s.length(); i++) { h ^= (uint8_t)s[i]; h *= 16777619u; }
  return h;
}

String Link::serialOf(const uint8_t* m) {
  char b[7];
  snprintf(b, sizeof b, "%02X%02X%02X", m[0], m[1], m[2]);
  return String(b);
}

static bool serialBytes(const String& s, uint8_t out[3]) {
  if (s.length() != 6) return false;
  for (int i = 0; i < 3; i++) {
    char h[3] = {s[i * 2], s[i * 2 + 1], 0};
    char* e;
    long v = strtol(h, &e, 16);
    if (*e) return false;
    out[i] = (uint8_t)v;
  }
  return true;
}

static String macHex(const uint8_t* m) {
  char b[13];
  snprintf(b, sizeof b, "%02X%02X%02X%02X%02X%02X", m[0], m[1], m[2], m[3], m[4], m[5]);
  return String(b);
}

static bool macFromHex(const String& s, uint8_t out[6]) {
  if (s.length() != 12) return false;
  for (int i = 0; i < 6; i++) {
    char h[3] = {s[i * 2], s[i * 2 + 1], 0};
    char* e;
    long v = strtol(h, &e, 16);
    if (*e) return false;
    out[i] = (uint8_t)v;
  }
  return true;
}

static bool zeroMac(const uint8_t* m) {
  for (int i = 0; i < 6; i++) if (m[i]) return false;
  return true;
}

// ---------------------------------------------------------------- Speichern
void Link::setMac(const uint8_t m[6]) {
  memcpy(mac, m, 6);
  serial = serialOf(mac + 3);
}

void Link::load() {
  uint8_t m[6];
  esp_read_mac(m, ESP_MAC_WIFI_STA);
  setMac(m);
  Preferences p;
  if (!p.begin("link", true)) return;
  role = p.getUChar("role", ROLE_SOLO);
  if (role > ROLE_SLAVE) role = ROLE_SOLO;
  key = p.getString("key", "");
  master = p.getString("master", "");
  macFromHex(p.getString("mmac", ""), masterMac);
  String js = p.getString("slaves", "[]");
  autoUpd = p.getUChar("autoupd", 0);
  p.end();
  JsonDocument doc;
  slaves.clear();
  if (deserializeJson(doc, js) == DeserializationError::Ok) {
    for (JsonObjectConst o : doc.as<JsonArrayConst>()) {
      if ((int)slaves.size() >= LINK_MAX_SLAVES) break;
      SlaveInfo s;
      s.serial = o["s"] | "";
      s.name = o["n"] | "";
      s.modules = constrain((int)(o["m"] | 12), 1, 24);
      macFromHex(o["mac"] | "", s.mac);
      if (s.serial.length() == 6) slaves.push_back(s);
    }
  }
  netId = key.length() ? linkHash(key) : 0;
  rev++;
}

void Link::save() {
  JsonDocument doc;
  JsonArray a = doc.to<JsonArray>();
  for (auto& s : slaves) {
    JsonObject o = a.add<JsonObject>();
    o["s"] = s.serial;
    o["n"] = s.name;
    o["m"] = s.modules;
    o["mac"] = macHex(s.mac);
  }
  String js;
  serializeJson(doc, js);
  Preferences p;
  p.begin("link", false);
  p.putUChar("role", role);
  p.putString("key", key);
  p.putString("master", master);
  p.putString("mmac", macHex(masterMac));
  p.putString("slaves", js);
  p.putUChar("autoupd", autoUpd);
  p.end();
  netId = key.length() ? linkHash(key) : 0;
}

// ---------------------------------------------------------------- Funk
static void onRecv(const esp_now_recv_info_t* info, const uint8_t* data, int len) {
  int rssi = (info && info->rx_ctrl) ? info->rx_ctrl->rssi : 0;
  verbund.rx(info->src_addr, data, len, rssi);
}

void Link::rx(const uint8_t* m, const uint8_t* data, int len, int rssi) {
  if (len < (int)sizeof(Hdr) || len > MAX_PKT || data[0] != 'S' || data[1] != 'D') return;
  portENTER_CRITICAL(&rxMux);
  uint8_t next = (rxHead + 1) % RX_SLOTS;
  if (next == rxTail) {
    rxDrop++;
  } else {
    LinkRxSlot& s = rxBuf[rxHead];
    memcpy(s.mac, m, 6);
    s.len = len;
    s.rssi = rssi;
    memcpy(s.data, data, len);
    rxHead = next;
  }
  portEXIT_CRITICAL(&rxMux);
}

bool Link::addPeer(const uint8_t* m) {
  if (esp_now_is_peer_exist(m)) return true;
  esp_now_peer_info_t p;
  memset(&p, 0, sizeof p);
  memcpy(p.peer_addr, m, 6);
  p.channel = 0;                         // aktueller Kanal (der des WLANs)
  p.ifidx = WIFI_IF_STA;
  p.encrypt = false;
  return esp_now_add_peer(&p) == ESP_OK;
}

void Link::begin(uint8_t modules) {
  myModules = modules;
  if (role == ROLE_SOLO) return;
  if (esp_now_init() != ESP_OK) {
    Serial.println("[link] ESP-NOW startet nicht");
    return;
  }
  esp_now_register_recv_cb(onRecv);
  addPeer(BCAST);
  for (auto& s : slaves) if (!zeroMac(s.mac)) s.peer = addPeer(s.mac);
  up = true;
  Serial.printf("[link] %s, Seriennummer %s%s\n", role == ROLE_MASTER ? "Master" : "Slave",
                serial.c_str(), key.length() ? ", mit Netzschluessel" : "");
}

bool Link::send(const uint8_t* dst, uint8_t type, const uint8_t* body, int len, const uint8_t dstSerial[3]) {
  if (!up) return false;
  uint8_t b[MAX_PKT];
  if ((int)sizeof(Hdr) + len > MAX_PKT) return false;
  Hdr* h = (Hdr*)b;
  h->m0 = 'S';
  h->m1 = 'D';
  h->ver = LINK_PKT_VER;
  h->type = type;
  h->net = netId;
  memcpy(h->src, mac + 3, 3);
  memcpy(h->dst, dstSerial, 3);
  h->seq = seq++;
  if (len) memcpy(b + sizeof(Hdr), body, len);
  bool ok = esp_now_send(dst, b, sizeof(Hdr) + len) == ESP_OK;
  txCount++;
  if (!ok) txErr++;
  return ok;
}

void Link::sendBeacon() {
  BeaconBody bb;
  memset(&bb, 0, sizeof bb);
  bb.modules = myModules;
  if (!serialBytes(master, bb.owner)) memset(bb.owner, 0, 3);
  bb.rssi = everRx ? lastRssi : 0;
  strncpy(bb.fw, FW_VERSION, sizeof bb.fw);
  bb.upd = updResult;
  bb.led = myLed;
  bb.build = fwBuild();
  bb.mcu = myMcu;
  send(BCAST, T_BEACON, (uint8_t*)&bb, sizeof bb, ALL3);
}

void Link::sendPair(SlaveInfo& s, bool force) {
  if (zeroMac(s.mac)) return;
  if (!s.peer) s.peer = addPeer(s.mac);
  PairBody pb{(uint8_t)(force ? 1 : 0)};
  uint8_t d[3];
  serialBytes(s.serial, d);
  send(s.mac, T_PAIR, (uint8_t*)&pb, sizeof pb, d);
}

void Link::loop(uint32_t now) {
  // Empfangenes abarbeiten
  while (true) {
    LinkRxSlot s;
    bool have = false;
    portENTER_CRITICAL(&rxMux);
    if (rxTail != rxHead) {
      s = rxBuf[rxTail];
      rxTail = (rxTail + 1) % RX_SLOTS;
      have = true;
    }
    portEXIT_CRITICAL(&rxMux);
    if (!have) break;
    rxCount++;
    handle(s.mac, s.data, s.len, s.rssi, now);
  }
  if (!up) return;
  if (role == ROLE_MASTER) updateLoop(now);
  if (role == ROLE_SLAVE && now - beaconT >= LINK_BEACON_MS) {
    beaconT = now;
    sendBeacon();
  }
  // Liste der gefundenen Geraete aufraeumen
  for (size_t i = 0; i < seen.size();) {
    if (now - seen[i].t > 20000) seen.erase(seen.begin() + i);
    else i++;
  }
}

void Link::handle(const uint8_t* src, const uint8_t* data, int len, int rssi, uint32_t now) {
  const Hdr* h = (const Hdr*)data;
  const uint8_t* body = data + sizeof(Hdr);
  int blen = len - sizeof(Hdr);
  String from = serialOf(h->src);
  bool forMe = memcmp(h->dst, mac + 3, 3) == 0;
  bool sameNet = h->net == netId;

  if (role == ROLE_MASTER && h->type == T_SENSOR) {         // Messwerte eines gekoppelten Slaves
    if (!sameNet || !forMe || h->ver != LINK_PKT_VER || blen < (int)sizeof(SensBody) || indexOf(from) < 0) return;
    SensBody sb;
    memcpy(&sb, body, sizeof sb);
    EnvReading r;
    r.chip = sb.chip;
    r.hasT = sb.flags & 1; r.hasH = sb.flags & 2; r.hasP = sb.flags & 4; r.hasG = sb.flags & 8;
    r.t = sb.t; r.h = sb.h; r.p = sb.p; r.g = sb.g;
    if (onSensor) onSensor(from, r);
    return;
  }
  if (role == ROLE_MASTER && h->type == T_BEACON) {
    if (from == serial) return;
    BeaconBody bb;
    memset(&bb, 0, sizeof bb);
    bool compat = h->ver == LINK_PKT_VER && blen >= BEACON_V30;      // v3.0-Slaves bleiben kompatibel
    if (compat) memcpy(&bb, body, min(blen, (int)sizeof bb));
    String owner;
    if (bb.owner[0] | bb.owner[1] | bb.owner[2]) owner = serialOf(bb.owner);
    char fw[9] = {0};
    memcpy(fw, bb.fw, 8);
    // Suchliste
    SeenUnit* u = nullptr;
    for (auto& x : seen) if (x.serial == from) u = &x;
    if (!u && seen.size() < 16) { seen.push_back(SeenUnit()); u = &seen.back(); }
    if (u) {
      u->serial = from;
      memcpy(u->mac, src, 6);
      u->modules = bb.modules ? bb.modules : 12;
      u->fw = fw;
      u->owner = owner;
      u->rssi = rssi;
      u->compat = compat;
      u->sameNet = sameNet;
      u->mcu = blen > BEACON_V314 && bb.mcu ? bb.mcu : MCU_ESP32C6;
      u->t = now;
    }
    if (!compat || !sameNet) return;
    int i = indexOf(from);
    if (i < 0) return;
    SlaveInfo& s = slaves[i];
    if (memcmp(s.mac, src, 6) != 0) {             // neue MAC (z.B. anderes Board mit gleicher Nummer)
      if (s.peer) esp_now_del_peer(s.mac);
      memcpy(s.mac, src, 6);
      s.peer = addPeer(s.mac);
      save();
    }
    uint8_t mods = constrain((int)bb.modules, 1, 24);
    if (mods != s.modules) {                       // andere Breite -> Zone neu anlegen
      s.modules = mods;
      save();
      rev++;
    }
    s.fw = fw;
    s.owner = owner;
    s.rssi = rssi;
    s.rssiSlave = bb.rssi;
    s.compat = compat;
    s.mcu = blen > BEACON_V314 && bb.mcu ? bb.mcu : MCU_ESP32C6;   // ohne Kennung: aeltere Firmware = C6
    s.netUpd = FwOnline::cmpVer(s.fw, "3.23") >= 0;       // holt sich Firmware selbst von GitHub
    // gleicher Chip: Master liefert seine eigene Firmware; anderer Chip: nur online (eigene Datei je Chip)
    s.canUpd = blen >= BEACON_V31 && (s.mcu == myMcu || (s.netUpd && strlen(FW_REPO)));
    s.build = blen >= BEACON_V32 ? bb.build : 0;
    // LED-Farbe stellt jeder Slave selbst ein (Hardware); nur im RAM, kommt mit jedem Beacon neu
    if (blen >= (int)sizeof(BeaconBody) && bb.led && ledColor(bb.led) == bb.led) s.led = bb.led;
    if (s.updT && bb.upd && msSince(now, s.updT) > 3000) {   // Slave meldet: Update fehlgeschlagen
      s.updErr = bb.upd;
      s.updT = 0;
    }
    s.seen = now;
    s.everSeen = true;
    if (!owner.length()) sendPair(s, false);       // Slave kennt uns (noch) nicht -> koppeln
    else if (owner == serial && s.sentT && now - s.sentT > 3000) s.sentT = 0;   // war weg -> sofort neu senden
    return;
  }

  if (role != ROLE_SLAVE || h->ver != LINK_PKT_VER || !sameNet || !forMe) return;
  bool fromMaster = master.length() && from == master;

  switch (h->type) {
    case T_PAIR: {
      bool force = blen >= 1 && body[0];
      if (!master.length() || fromMaster || force) {
        bool changed = !fromMaster;
        master = from;
        memcpy(masterMac, src, 6);
        if (changed) {
          save();
          everRx = false;                          // neuer Master: bis zum ersten Bild "warte"
          Serial.printf("[link] gekoppelt mit Master %s\n", master.c_str());
        }
        beaconT = 0;                               // gleich bestaetigen
      }
      return;
    }
    case T_IDENT:
      identUntil = now + 1000UL * (blen >= 1 ? constrain((int)body[0], 1, 30) : 6);
      return;
    default:
      break;
  }
  if (!fromMaster) return;
  if (h->type == T_BEEP) {                          // Master: Ton fuer Fehler/Stoerung
    if (blen >= 1 && onBeep) {                      // ab v3.27 optional die Melodie hinter dem Muster
      String m;
      if (blen > 1) { m.reserve(blen); for (int i = 1; i < blen; i++) m += (char)body[i]; }
      onBeep(body[0], m);
    }
    return;
  }
  if (h->type == T_UPDATE) {                        // Master bietet seine Firmware an
    if (blen < (int)sizeof(UpdBody)) return;
    UpdBody ub;
    memcpy(&ub, body, sizeof ub);
    memcpy(updIp, ub.ip, 4);
    updPort = ub.port;
    updToken = ub.token;
    updSize = ub.size;
    updResult = 0;
    updPending = true;                              // laeuft in loop() (runUpdate), nicht im Funk-Callback
    return;
  }
  if (h->type == T_UPDNET) {                        // Master: Version X von GitHub holen (eigene Datei je Chip)
    if (blen < (int)sizeof(UpdNetBody)) return;
    char v[13] = {0};
    memcpy(v, body, 12);
    netUpdVer = v;
    updResult = 0;
    return;
  }
  lastRssi = rssi;
  switch (h->type) {
    case T_UNPAIR:
      unpair();
      return;
    case T_FRAME: {
      if (blen < (int)sizeof(FrameBody)) return;
      FrameBody fb;
      memcpy(&fb, body, sizeof fb);
      int nb = fb.n * 8;
      if (blen < (int)sizeof(FrameBody) + nb) return;
      sFrame.assign(body + sizeof(FrameBody), body + sizeof(FrameBody) + nb);
      sText = false;
      sBright = fb.bright;
      sOn = fb.flags & F_ON;
      break;
    }
    case T_TEXT: {
      if (blen < (int)sizeof(TextBody)) return;
      TextBody tb;
      memcpy(&tb, body, sizeof tb);
      if (blen < (int)sizeof(TextBody) + tb.len || tb.total > LINK_TEXT_MAX || tb.off + tb.len > tb.total) return;
      sBright = tb.bright;
      sOn = tb.flags & F_ON;
      sBlink = tb.flags & F_BLINK;
      sRep = tb.rep;
      sSpeed = tb.speed ? tb.speed : SCROLL_MS;
      if (sText && tb.hash == sHash) {             // laeuft schon: nur Zeit abgleichen
        uint32_t cur = sEl0 + (now - sRxT);
        int32_t diff = (int32_t)(tb.el - cur);
        if (diff > 3 * sSpeed || diff < -3 * sSpeed) { sEl0 = tb.el; sRxT = now; }
        break;
      }
      int parts = tb.total ? (tb.total + CHUNK - 1) / CHUNK : 1;
      if (tb.hash != asmHash || tb.total != asmTotal) {
        asmHash = tb.hash;
        asmTotal = tb.total;
        asmBuf.assign(tb.total, 0);
        asmMask = 0;
        asmParts = parts;
      }
      if (tb.len) memcpy(asmBuf.data() + tb.off, body + sizeof(TextBody), tb.len);
      asmMask |= 1 << (tb.off / CHUNK);
      if (asmMask == (uint8_t)((1 << asmParts) - 1)) {
        String s;
        s.reserve(asmTotal);
        for (uint16_t i = 0; i < asmTotal; i++) s += (char)asmBuf[i];
        if (linkHash(s) == tb.hash) {
          sStr = s;
          sHash = tb.hash;
          sW = 0;                                  // Breite misst slaveDraw (braucht das Display)
          sText = true;
          sEl0 = tb.el;
          sRxT = now;
        }
        asmHash = 0;
      }
      break;
    }
    case T_MATRIX: {                               // ab v3.34: Regen im Rack
      if (blen < (int)sizeof(MxBody)) return;
      MxBody mb;
      memcpy(&mb, body, sizeof mb);
      sMxRain = mb.flags & MXF_RAIN;
      sMxPower = mb.flags & MXF_ON;
      sMxBright = mb.bright;
      sMxRx = now;
      if (sMxRain) {
        sMxRun.active = true;
        memcpy(sMxRun.id, mb.id, 8);
        sMxRun.id[8] = 0;
        sMxRun.start = now - mb.t;
        sMxRun.dur = mb.dur;
        sMxRun.seed = mb.seed;
        sMxRun.spd = mb.spd;
        sMxRun.dens = mb.dens;
        sMxRun.stopping = mb.flags & MXF_STOP;
        sMxRun.stopT = mb.stopT;
        sMxRun.fade = mb.fade;
        sMxRack.idx = mb.idx;
        sMxRack.n = mb.n;
        sMxRack.gap = mb.gap;
        sMxRack.W = mb.W;
        sMxRack.w = mb.w;
        if (mb.lvl) { sMxLvl = mb.lvl; sMxLvlT = now ? now : 1; }
        if (mb.pk) sMxPkT = now ? now : 1;
      }
      break;
    }
    default:
      return;
  }
  everRx = true;
  lastRx = now;
}

// ---------------------------------------------------------------- Master
int Link::indexOf(const String& s) const {
  for (size_t i = 0; i < slaves.size(); i++) if (slaves[i].serial == s) return i;
  return -1;
}

String Link::add(const String& sIn, const String& name, bool force) {
  String s = sIn;
  s.trim();
  s.toUpperCase();
  uint8_t b[3];
  if (!serialBytes(s, b)) return "Seriennummer: 6 Hex-Zeichen, z.B. A1B2C3";
  if (s == serial) return "das ist dieses Geraet";
  if (indexOf(s) >= 0) {                           // schon in der Liste: ggf. vom anderen Master uebernehmen
    if (!force) return "schon in der Liste";
    sendPair(slaves[indexOf(s)], true);
    return "";
  }
  if ((int)slaves.size() >= LINK_MAX_SLAVES) return "maximal " + String(LINK_MAX_SLAVES) + " Slaves";
  SlaveInfo si;
  si.serial = s;
  si.name = name.length() ? name.substring(0, 24) : String("Slave ") + s;
  for (auto& u : seen) if (u.serial == s) {        // per Suche gefunden: MAC/Breite schon bekannt
    memcpy(si.mac, u.mac, 6);
    si.modules = constrain((int)u.modules, 1, 24);
  }
  slaves.push_back(si);
  save();
  rev++;
  SlaveInfo& n = slaves.back();
  if (!zeroMac(n.mac)) sendPair(n, force);
  return "";
}

bool Link::remove(const String& s) {
  int i = indexOf(s);
  if (i < 0) return false;
  SlaveInfo& si = slaves[i];
  if (!zeroMac(si.mac)) {
    uint8_t d[3];
    serialBytes(si.serial, d);
    send(si.mac, T_UNPAIR, nullptr, 0, d);
    if (si.peer) esp_now_del_peer(si.mac);
  }
  slaves.erase(slaves.begin() + i);
  save();
  rev++;
  return true;
}

bool Link::rename(const String& s, const String& name) {
  int i = indexOf(s);
  if (i < 0) return false;
  String n = name;
  n.trim();
  slaves[i].name = n.length() ? n.substring(0, 24) : String("Slave ") + s;
  save();
  return true;
}

bool Link::move(const String& s, int dir) {
  int i = indexOf(s), j = i + (dir < 0 ? -1 : 1);
  if (i < 0 || j < 0 || j >= (int)slaves.size()) return false;
  std::swap(slaves[i], slaves[j]);
  save();
  rev++;
  return true;
}

bool Link::identify(const String& s, uint8_t sec) {
  const uint8_t* m = nullptr;
  int i = indexOf(s);
  if (i >= 0 && !zeroMac(slaves[i].mac)) m = slaves[i].mac;
  for (auto& u : seen) if (!m && u.serial == s) m = u.mac;
  uint8_t d[3];
  if (!m || !serialBytes(s, d)) return false;
  addPeer(m);
  IdentBody ib{sec};
  return send(m, T_IDENT, (uint8_t*)&ib, sizeof ib, d);
}

void Link::sendText(SlaveInfo& s, const ZoneOut& o, uint8_t bright, bool on, uint32_t now, uint32_t hash) {
  uint8_t d[3];
  serialBytes(s.serial, d);
  // Text auf LINK_TEXT_MAX kuerzen (an UTF-8-Grenze) - der Master zeigt in der Vorschau dasselbe
  int total = min((int)o.s.length(), LINK_TEXT_MAX);
  while (total > 0 && total < (int)o.s.length() && ((uint8_t)o.s[total] & 0xC0) == 0x80) total--;
  uint8_t b[MAX_PKT];
  for (int off = 0; off < total || off == 0; off += CHUNK) {
    TextBody tb;
    tb.bright = bright;
    tb.flags = (on ? F_ON : 0) | (o.blink ? F_BLINK : 0);
    tb.rep = o.rep;
    tb.el = now - o.t0;
    tb.speed = o.speed ? o.speed : SCROLL_MS;
    tb.hash = hash;
    tb.total = total;
    tb.off = off;
    tb.len = min(CHUNK, total - off);
    memcpy(b, &tb, sizeof tb);
    if (tb.len) memcpy(b + sizeof tb, o.s.c_str() + off, tb.len);
    send(s.mac, T_TEXT, b, sizeof tb + tb.len, d);
    if (!total) break;
  }
}

void Link::push(int i, Display& vd, const ZoneOut& o, uint8_t bright, bool on, uint32_t now) {
  if (!up || i < 0 || i >= (int)slaves.size()) return;
  SlaveInfo& s = slaves[i];
  if (zeroMac(s.mac)) return;                      // noch nie gesehen
  if (!s.peer) s.peer = addPeer(s.mac);
  uint32_t keep = online(s, now) ? LINK_KEEP_MS : 2000;
  bool due = !s.sentT || now - s.sentT >= keep;
  if (o.text) {
    String t = o.s;
    if ((int)t.length() > LINK_TEXT_MAX) {
      int k = LINK_TEXT_MAX;
      while (k > 0 && ((uint8_t)t[k] & 0xC0) == 0x80) k--;
      t = t.substring(0, k);
    }
    uint32_t h = linkHash(t);
    bool changed = !s.sentText || h != s.sentHash || o.t0 != s.sentT0 || (uint8_t)o.blink != s.sentBlink ||
                   o.rep != s.sentRep || o.speed != s.sentSpeed || bright != s.sentBright || (uint8_t)on != s.sentOn;
    if (!changed && !due) return;
    sendText(s, o, bright, on, now, h);
    s.sentText = true;
    s.sentHash = h;
    s.sentT0 = o.t0;
    s.sentBlink = o.blink;
    s.sentRep = o.rep;
    s.sentSpeed = o.speed;
  } else {
    const uint8_t* f = vd.frame();
    int nb = vd.frameBytes();
    bool changed = s.sentText || bright != s.sentBright || (uint8_t)on != s.sentOn ||
                   (int)s.sentFrame.size() != nb || memcmp(s.sentFrame.data(), f, nb) != 0;
    if (!changed && !due) return;
    uint8_t b[MAX_PKT];
    FrameBody fb{bright, (uint8_t)(on ? F_ON : 0), (uint8_t)vd.modules()};
    memcpy(b, &fb, sizeof fb);
    memcpy(b + sizeof fb, f, nb);
    uint8_t d[3];
    serialBytes(s.serial, d);
    send(s.mac, T_FRAME, b, sizeof fb + nb, d);
    s.sentText = false;
    s.sentFrame.assign(f, f + nb);
  }
  s.sentBright = bright;
  s.sentOn = on;
  s.sentT = now;
}

// ---------------------------------------------------------------- Build-Kennung
// Die ersten 4 Byte der SHA-256 der ELF-Datei: esptool traegt sie bei jedem Kompilieren in die App-Beschreibung ein.
// So unterscheiden sich zwei Staende auch dann, wenn die Versionsnummer gleich geblieben ist.
uint32_t fwBuild() {
  static uint32_t b = 0;
  if (b) return b;
  const esp_app_desc_t* d = esp_app_get_description();
  b = ((uint32_t)d->app_elf_sha256[0] << 24) | ((uint32_t)d->app_elf_sha256[1] << 16) |
      ((uint32_t)d->app_elf_sha256[2] << 8) | d->app_elf_sha256[3];
  if (!b) b = 1;
  return b;
}

static String buildHex(uint32_t v) {
  char b[9];
  snprintf(b, sizeof b, "%08lx", (unsigned long)v);
  return String(b);
}

String fwBuildText() { return buildHex(fwBuild()); }

// ---------------------------------------------------------------- Firmware an Slaves
const char* Link::updErrText(uint8_t e) {
  switch (e) {
    case 1: return "Download vom Master fehlgeschlagen";
    case 2: return "Groesse passt nicht / kein Platz";
    case 3: return "Abbruch beim Schreiben";
    case 4: return "Pruefung fehlgeschlagen";
    case 9: return "keine Antwort vom Slave";
    case OUPD_NET: case OUPD_NO_RELEASE: case OUPD_NO_FILE: case OUPD_SHA: case OUPD_TIME: case OUPD_BUSY:
      return FwOnline::errText(e);
    default: return e ? "Fehler" : "";
  }
}

bool Link::fwTokenOk(const String& t) const {
  if (!fwToken || (int32_t)(millis() - fwTokenUntil) > 0) return false;
  char b[9];
  snprintf(b, sizeof b, "%08lx", (unsigned long)fwToken);
  return t == b;
}

String Link::update(const String& sIn) {
  String s = sIn;
  s.toUpperCase();
  int i = indexOf(s);
  if (i < 0) return "unbekannte Seriennummer";
  SlaveInfo& si = slaves[i];
  if (si.everSeen && si.mcu != myMcu && !si.netUpd)
    return String("Slave ist ein ") + mcuName(si.mcu) + ", der Master ein " + mcuName(myMcu) +
           " - einmal per Browser mit seiner eigenen Firmware aktualisieren (ab 3.23 geht es dann online)";
  if (!si.canUpd && si.everSeen) return "Slave hat v" + si.fw + " - die kann das noch nicht, einmal per Browser aktualisieren";
  for (auto& x : slaves)                                    // immer nur einer gleichzeitig
    if (x.updT && &x != &si) { si.updQueued = true; return ""; }
  if (!online(si, millis())) { si.updQueued = true; return ""; }
  uint32_t now = millis();
  if (si.mcu != myMcu) {                                    // anderer Chip: Slave holt seine Datei von GitHub
    if (!strlen(FW_REPO)) return "Online-Update ist aus (FW_REPO in config.h)";
    UpdNetBody nb;
    memset(&nb, 0, sizeof nb);
    strncpy(nb.fw, FW_VERSION, sizeof nb.fw);
    uint8_t d[3];
    serialBytes(si.serial, d);
    if (!send(si.mac, T_UPDNET, (uint8_t*)&nb, sizeof nb, d)) return "Funk: Senden fehlgeschlagen";
    si.updT = now;
    si.updTry = now;
    si.updTarget = FW_VERSION;
    si.updErr = 0;
    si.updQueued = false;
    Serial.printf("[link] %s (%s) holt %s von GitHub\n", si.serial.c_str(), mcuName(si.mcu), FW_VERSION);
    return "";
  }
  uint32_t size = ESP.getSketchSize();
  if (!size) return "eigene Firmware nicht lesbar";
  if (!fwToken || (int32_t)(now - fwTokenUntil) > 0) fwToken = (uint32_t)random(1, 0x7FFFFFFF) ^ (now << 7);
  fwTokenUntil = now + 300000UL;
  UpdBody ub;
  memset(&ub, 0, sizeof ub);
  IPAddress ip = WiFi.localIP();
  for (int k = 0; k < 4; k++) ub.ip[k] = ip[k];
  ub.port = 80;
  ub.token = fwToken;
  ub.size = size;
  strncpy(ub.fw, FW_VERSION, sizeof ub.fw);
  uint8_t d[3];
  serialBytes(si.serial, d);
  if (!send(si.mac, T_UPDATE, (uint8_t*)&ub, sizeof ub, d)) return "Funk: Senden fehlgeschlagen";
  si.updT = now;
  si.updTry = now;
  si.updTarget = FW_VERSION;
  si.updErr = 0;
  si.updQueued = false;
  Serial.printf("[link] Firmware an %s (%lu Byte)\n", si.serial.c_str(), (unsigned long)size);
  return "";
}

// Master: Regen fuer Slave i (rain = er soll jetzt regnen). Bei Aenderung (Start/Stopp/beat) sofort,
// sonst jede Sekunde. Endet der Regen dort, einmal "aus" senden und das normale Bild sofort neu schicken.
void Link::pushMatrix(int i, bool rain, bool on, uint8_t bright, uint32_t now) {
  if (!up || i < 0 || i >= (int)slaves.size()) return;
  SlaveInfo& s = slaves[i];
  if (zeroMac(s.mac)) return;
  if (!rain && !s.mxOn) return;
  if (rain && s.mxOn && s.mxRev == mx.rev && now - s.mxT < 1000 && (uint8_t)on == s.mxPower && bright == s.mxBright) return;
  if (!s.peer) s.peer = addPeer(s.mac);
  MxBody mb;
  memset(&mb, 0, sizeof mb);
  mb.flags = (rain ? MXF_RAIN : 0) | (mx.run.stopping ? MXF_STOP : 0) | (on ? MXF_ON : 0);
  mb.idx = i + 1;
  mb.n = mx.rack.n;
  mb.gap = mx.rack.gap;
  mb.W = mx.rack.W;
  mb.w = s.modules * 8;
  mb.dens = mx.run.dens;
  mb.spd = mx.run.spd;
  mb.fade = mx.run.fade;
  mb.seed = mx.run.seed;
  mb.dur = mx.run.dur;
  mb.stopT = mx.run.stopT;
  mb.t = mx.run.t(now);
  mb.bright = bright;
  bool fresh = s.mxRev != mx.rev;                 // beat nur einmal weitergeben
  mb.lvl = fresh && mx.lvlT && now - mx.lvlT < 100 ? mx.lvl : 0;
  mb.pk = fresh && mx.pkT && now - mx.pkT < 100;
  memcpy(mb.id, mx.run.id, 8);
  uint8_t d[3];
  serialBytes(s.serial, d);
  send(s.mac, T_MATRIX, (uint8_t*)&mb, sizeof mb, d);
  s.mxRev = mx.rev;
  s.mxT = now;
  s.mxPower = on;
  s.mxBright = bright;
  if (!rain) {                                    // vorbei: normales Bild gleich wieder schicken
    s.sentT = 0;
    s.sentFrame.clear();
    s.sentText = false;
  }
  s.mxOn = rain;
}

void Link::beepSlaves(uint8_t pattern, const String& rtttl) {
  if (role != ROLE_MASTER) return;
  uint32_t now = millis();
  uint8_t b[1 + RTTTL_LINK_MAX];
  b[0] = pattern;
  int n = (int)rtttl.length() <= RTTTL_LINK_MAX ? rtttl.length() : 0;   // zu lang: Slave spielt das Muster
  if (n) memcpy(b + 1, rtttl.c_str(), n);
  for (auto& s : slaves) {
    if (!online(s, now) || zeroMac(s.mac)) continue;
    uint8_t d[3];
    serialBytes(s.serial, d);
    send(s.mac, T_BEEP, b, 1 + n, d);
  }
}

int Link::updateAll() {
  int n = 0;
  for (auto& s : slaves)
    if (s.everSeen && s.canUpd && outdated(s) && !s.updT) { s.updQueued = true; n++; }
  return n;
}

void Link::updateLoop(uint32_t now) {
  bool running = false;
  for (auto& s : slaves) {
    if (!s.updT) {
      if (s.updErr && !outdated(s)) s.updErr = 0;          // inzwischen aktuell (z. B. per Browser) -> Fehler erledigt
      continue;
    }
    if (!outdated(s) && (int32_t)(s.seen - s.updT) > 3000) { s.updT = 0; s.updErr = 0; }   // meldet sich nach dem Neustart
    else if (msSince(now, s.updT) > 180000UL) { s.updT = 0; if (!s.updErr) s.updErr = 9; }
    else running = true;
  }
  if (running) return;
  if (autoUpd)
    for (auto& s : slaves)
      if (online(s, now) && s.canUpd && s.owner == serial && outdated(s) &&
          (!s.updTry || msSince(now, s.updTry) > 600000UL))
        s.updQueued = true;
  for (auto& s : slaves)
    if (s.updQueued && online(s, now)) {
      String err = update(s.serial);
      if (err.length()) { s.updQueued = false; Serial.printf("[link] Update %s: %s\n", s.serial.c_str(), err.c_str()); }
      break;
    }
}

void Link::runUpdate(Display& d) {
  updPending = false;
  char url[64];
  snprintf(url, sizeof url, "http://%u.%u.%u.%u:%u/fw.bin?t=%08lx", updIp[0], updIp[1], updIp[2], updIp[3], updPort,
           (unsigned long)updToken);
  Serial.printf("[link] Firmware-Update vom Master: %s (%lu Byte)\n", url, (unsigned long)updSize);
  applyPower(d, true, sBright > 2 ? sBright : 2);
  auto bar = [&](int pct) {
    d.clear();
    d.text("Update", 0);
    int x0 = d.textWidth("Update") + 3, w = d.W - x0 - 1;
    d.rect(x0, 1, w, 6);
    d.fillRect(x0 + 1, 2, (w - 2) * pct / 100, 4);
    d.show();
  };
  bar(0);
  WiFiClient c;
  HTTPClient http;
  http.setTimeout(15000);
  uint8_t err = 0;
  int len = -1;
  if (!http.begin(c, url)) err = 1;
  if (!err && http.GET() != 200) err = 1;
  if (!err) {
    len = http.getSize();
    if (len <= 0 || (uint32_t)len != updSize || !Update.begin(len)) err = 2;
  }
  if (!err) {
    Stream* st = http.getStreamPtr();
    static uint8_t buf[1024];
    int got = 0, lastPct = -1;
    uint32_t lastData = millis();
    while (got < len) {
      int a = st->available();
      if (a > 0) {
        int n = st->readBytes((char*)buf, min(min(a, (int)sizeof buf), len - got));
        if (n <= 0 || Update.write(buf, n) != (size_t)n) { err = 3; break; }
        got += n;
        lastData = millis();
        int pct = (int)((int64_t)got * 100 / len);
        if (pct != lastPct) { lastPct = pct; bar(pct); }
      } else {
        if (millis() - lastData > 15000) { err = 3; break; }
        delay(2);
      }
#if WDT_SEC
      esp_task_wdt_reset();
#endif
    }
    if (err) Update.abort();
    else if (!Update.end(true)) err = 4;
  }
  http.end();
  if (!err) {
    Serial.println("[link] Update ok, Neustart");
    bar(100);
    delay(300);
    ESP.restart();
    return;
  }
  Serial.printf("[link] Update fehlgeschlagen: %s\n", updErrText(err));
  updResult = err;
  beaconT = 0;                                       // Fehler gleich melden
  d.clear();
  d.text("Update Fehler", 0);
  d.show();
  delay(1500);
}

// ---------------------------------------------------------------- Slave
void Link::sendSensor(const EnvReading& r) {
  if (role != ROLE_SLAVE || !master.length() || zeroMac(masterMac)) return;
  addPeer(masterMac);
  SensBody sb{r.chip, (uint8_t)((r.hasT ? 1 : 0) | (r.hasH ? 2 : 0) | (r.hasP ? 4 : 0) | (r.hasG ? 8 : 0)), r.t, r.h, r.p, r.g};
  uint8_t d[3];
  serialBytes(master, d);
  send(masterMac, T_SENSOR, (uint8_t*)&sb, sizeof sb, d);
}

void Link::unpair() {
  master = "";
  memset(masterMac, 0, 6);
  save();
  everRx = false;
  sText = false;
  sFrame.clear();
  Serial.println("[link] Kopplung geloest");
}

void Link::applyPower(Display& d, bool on, uint8_t bright) {
  if (curPower != (int8_t)on) {
    curPower = on;
    d.power(on);
  }
  if (on && curBright != (int8_t)bright) {
    curBright = bright;
    d.brightness(bright);
  }
}

void Link::slaveDraw(Display& d, uint32_t now) {
  if (identUntil && (int32_t)(identUntil - now) > 0) {      // "Identifizieren": Rahmen + Nummer blinken
    applyPower(d, true, sBright > 4 ? sBright : 4);
    d.clear();
    if ((now / 300) % 2) {
      d.rect(0, 0, d.W, 8);
      d.textCenter(serial.c_str(), 0, d.W);
    }
    return;
  }
  identUntil = 0;
  if (!everRx && quietStart && now < 60000) {               // naechtlicher Neustart: nicht aufleuchten
    applyPower(d, false, sBright);
    d.clear();
    return;
  }
  if (!everRx) {                                            // noch kein Kontakt seit dem Start
    applyPower(d, true, sBright);
    String m = "SLAVE " + serial + " - warte";
    d.loopText(m.c_str(), d.textWidth(m.c_str()), now, false, SCROLL_MS);
    return;
  }
  if (now - lastRx > LINK_TIMEOUT_MS) {                      // Master weg -> dunkel
    applyPower(d, false, sBright);
    d.clear();
    return;
  }
  // digitaler Regen: der Master schickt Lauf und Lage, gezeichnet wird hier (fluessig, ohne Bild per Funk)
  if (sMxRain && now - sMxRx < 3000 && mxVisible(sMxRun, sMxRack, now)) {
    applyPower(d, sMxPower, min(15, sMxBright + mxBoost(sMxLvl, sMxLvlT, sMxPkT, now)));
    d.clear();
    if (sMxPower) mxDraw(d, sMxRun, sMxRack, now);
    return;
  }
  applyPower(d, sOn, sBright);
  if (!sOn) {
    d.clear();
    return;
  }
  if (sText) {
    if (!sW) sW = d.textWidth(sStr.c_str());
    uint32_t el = sEl0 + (now - sRxT);
    // Lauftext mit fester Anzahl Durchlaeufe: danach dunkel, auch wenn das naechste Paket fehlt
    bool done = sRep && (sW <= d.W ? el > 3000UL * sRep : el / sSpeed >= (uint32_t)(d.W + sW) * sRep);
    if (done) d.clear();
    else d.loopText(sStr.c_str(), sW, el, sBlink, sSpeed);
  } else {
    d.clear();
    d.load(sFrame.data(), sFrame.size());
  }
}

bool Link::slaveRaining(uint32_t now) const {
  return role == ROLE_SLAVE && sMxRain && now - sMxRx < 3000 && mxVisible(sMxRun, sMxRack, now);
}

// ---------------------------------------------------------------- Status fuer die Web-UI
void Link::stateJson(JsonObject o, uint32_t now) {
  o["role"] = role == ROLE_MASTER ? "master" : role == ROLE_SLAVE ? "slave" : "solo";
  o["serial"] = serial;
  o["key"] = key;
  o["ready"] = up;
  o["proto"] = LINK_PKT_VER;
  o["tx"] = txCount;
  o["tx_err"] = txErr;
  o["rx"] = rxCount;
  o["rx_drop"] = rxDrop;
  o["channel"] = WiFi.channel();
  if (role == ROLE_SLAVE) {
    o["master"] = master;
    o["contact"] = everRx;
    o["connected"] = everRx && now - lastRx <= LINK_TIMEOUT_MS;
    if (everRx) {
      o["age"] = (now - lastRx) / 1000;
      o["rssi"] = lastRssi;
    }
  }
  if (role == ROLE_MASTER) {
    JsonArray a = o["slaves"].to<JsonArray>();
    for (auto& s : slaves) {
      JsonObject x = a.add<JsonObject>();
      x["serial"] = s.serial;
      x["name"] = s.name;
      x["modules"] = s.modules;
      if (s.led) x["led"] = String(s.led);
      x["online"] = online(s, now);
      x["paired"] = s.owner == serial;
      if (s.owner.length() && s.owner != serial) x["owner"] = s.owner;
      if (s.everSeen) {
        x["age"] = (now - s.seen) / 1000;
        x["rssi"] = s.rssi;
        if (s.rssiSlave) x["rssi_slave"] = s.rssiSlave;
        x["fw"] = s.fw;
      }
      if (!s.compat) x["incompatible"] = true;
      x["can_update"] = s.canUpd;
      if (s.everSeen) x["chip"] = mcuName(s.mcu);
      if (s.everSeen && s.mcu != myMcu && s.canUpd) x["via"] = "github";   // holt seine Datei selbst
      x["outdated"] = outdated(s);
      if (s.build) x["build"] = buildHex(s.build);
      if (s.updT) {
        x["upd"] = "running";
        x["upd_s"] = (now - s.updT) / 1000;
      } else if (s.updQueued) {
        x["upd"] = "queued";
      } else if (s.updErr) {
        x["upd"] = "failed";
        x["upd_err"] = updErrText(s.updErr);
      }
    }
    JsonArray f = o["found"].to<JsonArray>();
    for (auto& u : seen) {
      if (indexOf(u.serial) >= 0) continue;
      JsonObject x = f.add<JsonObject>();
      x["serial"] = u.serial;
      x["modules"] = u.modules;
      x["fw"] = u.fw;
      x["rssi"] = u.rssi;
      x["age"] = (now - u.t) / 1000;
      if (u.owner.length()) x["owner"] = u.owner;
      if (!u.compat) x["incompatible"] = true;
      if (!u.sameNet) x["other_net"] = true;
      x["chip"] = mcuName(u.mcu);
    }
    o["fw"] = FW_VERSION;
    o["fw_build"] = fwBuildText();
    o["chip"] = mcuName(myMcu);
    o["autoupd"] = autoUpd;
  }
}
