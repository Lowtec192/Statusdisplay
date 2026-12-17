// Iob.cpp - Verbindung zum ioBroker-Adapter per WebSocket (Protokoll siehe Iob.h)
#include "Iob.h"
#include "config.h"
#include "Settings.h"
#include <WebSocketsServer.h>
#include <algorithm>
#include <esp_system.h>

Iob iob;

static WebSocketsServer* ws = nullptr;
static_assert(WEBSOCKETS_SERVER_CLIENT_MAX <= 8, "Iob::MAXC zu klein");

static uint32_t fnv(uint32_t h, const String& s) {
  for (unsigned i = 0; i < s.length(); i++) { h ^= (uint8_t)s[i]; h *= 16777619U; }
  h ^= 0xFF;
  h *= 16777619U;
  return h;
}

bool Iob::isTrue(const String& v) {
  String l = v;
  l.trim();
  l.toLowerCase();
  if (l == "true" || l == "on" || l == "an" || l == "ein" || l == "ja" || l == "yes" || l == "ok") return true;
  if (!l.length()) return false;
  char* end = nullptr;
  double d = strtod(l.c_str(), &end);
  return end && *end == 0 && d != 0;
}

bool Iob::validId(const String& id) {
  if (!id.length() || id.length() > IOB_ID_MAX) return false;
  for (unsigned i = 0; i < id.length(); i++) {
    char c = id[i];
    if (c == ' ' || c == '"' || c == '\\' || (uint8_t)c < 32) return false;
  }
  return true;
}

void Iob::begin(uint16_t port) {
  if (started) return;
  wsPort = port;
  char b[17];
  snprintf(b, sizeof b, "%08lx%08lx", (unsigned long)esp_random(), (unsigned long)esp_random());
  tok = b;
  ws = new WebSocketsServer(port);
  ws->begin();
  ws->onEvent([](uint8_t num, WStype_t type, uint8_t* payload, size_t len) { iob.event(num, (int)type, payload, len); });
  ws->enableHeartbeat(15000, 4000, 2);
  started = true;
  refreshIds(true);
  Serial.printf("[iob] WebSocket auf Port %u\n", port);
}

void Iob::event(uint8_t num, int type, const uint8_t* payload, size_t len) {
  if (num >= MAXC) return;
  switch ((WStype_t)type) {
    case WStype_CONNECTED:
      roles[num] = R_NONE;
      break;
    case WStype_DISCONNECTED:
      if (roles[num] == R_ADAPTER) Serial.printf("[iob] Adapter getrennt (#%u)\n", num);
      roles[num] = R_NONE;
      break;
    case WStype_TEXT:
      handle(num, (const char*)payload, len);
      break;
    default:
      break;
  }
}

void Iob::sendTo(Role r, const String& s) {
  if (!ws) return;
  for (uint8_t i = 0; i < MAXC; i++)
    if (roles[i] == r) ws->sendTXT(i, s.c_str(), s.length());
}

void Iob::sendInfo(uint8_t num) {
  JsonDocument d;
  d["t"] = "info";
  d["device"] = "statusdisplay";
  d["version"] = FW_VERSION;
  d["name"] = settings.host;
  d["serial"] = serial;
  JsonArray a = d["ids"].to<JsonArray>();
  for (auto& id : ids) a.add(id);
  String s;
  serializeJson(d, s);
  ws->sendTXT(num, s.c_str(), s.length());
  if (roles[num] == R_UI) {          // bekannte Werte fuer die Anzeige in der Web-UI
    JsonDocument v;
    v["t"] = "vals";
    JsonObject o = v["v"].to<JsonObject>();
    for (auto& kv : vals) o[kv.first] = kv.second;
    String sv;
    serializeJson(v, sv);
    ws->sendTXT(num, sv.c_str(), sv.length());
  }
}

bool Iob::wanted(const String& id) const {
  return std::find(ids.begin(), ids.end(), id) != ids.end();
}

void Iob::store(const String& id, const String& val) {
  if (!wanted(id)) return;            // nur, was wir brauchen (Speicher)
  vals[id] = val;
  rxCount++;
  if (onValue) onValue(id, val);
}

void Iob::handle(uint8_t num, const char* p, size_t len) {
  // Suchantwort des Adapters ungeparst an die Web-UI weiterreichen: {"t":"objr","to":3,...}
  static const char OBJR[] = "{\"t\":\"objr\",\"to\":";
  if (roles[num] == R_ADAPTER && len > sizeof(OBJR) && !strncmp(p, OBJR, sizeof(OBJR) - 1)) {
    lastAdapterT = millis();
    int to = atoi(p + sizeof(OBJR) - 1);
    if (to >= 0 && to < MAXC && roles[to] == R_UI) ws->sendTXT(to, p, len);
    return;
  }
  if (len > 4096) return;             // alles andere ist klein
  JsonDocument d;
  if (deserializeJson(d, p, len)) return;
  const char* t = d["t"] | "";
  if (!strcmp(t, "hello")) {
    bool ui = !strcmp(d["role"] | "adapter", "ui");
    String key = d["key"] | "";
    bool ok = ui ? (key.length() && key == tok) || (uiOpen && uiOpen())
                 : !adapterAuth || adapterAuth(key, d["user"] | "", d["pass"] | "");
    if (!ok) {
      static const char E[] = "{\"t\":\"error\",\"msg\":\"Anmeldung abgelehnt (API-Schlüssel bzw. Benutzer/Passwort)\"}";
      ws->sendTXT(num, E, sizeof(E) - 1);
      ws->disconnect(num);
      return;
    }
    roles[num] = ui ? R_UI : R_ADAPTER;
    refreshIds(false);                 // gerade geaenderte Dienste gleich mitnehmen
    if (!ui) {
      lastAdapterT = millis();
      lastSig = "";                    // ersten Zustand gleich melden
      Serial.printf("[iob] Adapter angemeldet (#%u)\n", num);
    }
    sendInfo(num);
    return;
  }
  if (roles[num] == R_NONE) return;
  if (roles[num] == R_ADAPTER) {
    lastAdapterT = millis();
    if (!strcmp(t, "val")) {
      String id = d["id"] | "";
      String v = d["val"].is<const char*>() ? String(d["val"].as<const char*>()) : d["val"].as<String>();
      store(id, v);
      JsonDocument f;                  // auch die Web-UI soll es sehen
      f["t"] = "val";
      f["id"] = id;
      f["val"] = v;
      String s;
      serializeJson(f, s);
      sendTo(R_UI, s);
    } else if (!strcmp(t, "vals")) {
      for (JsonPair kv : d["v"].as<JsonObject>())
        store(kv.key().c_str(), kv.value().is<const char*>() ? String(kv.value().as<const char*>()) : kv.value().as<String>());
    }
    return;
  }
  // Web-UI
  if (!strcmp(t, "objq")) {
    d["to"] = num;
    d["max"] = 6000;                   // Antwort klein halten (wenig RAM)
    String s;
    serializeJson(d, s);
    bool sent = false;
    for (uint8_t i = 0; i < MAXC && !sent; i++)
      if (roles[i] == R_ADAPTER) sent = ws->sendTXT(i, s.c_str(), s.length());
    if (!sent) {
      JsonDocument r;
      r["t"] = "objr";
      r["req"] = d["req"];
      r["error"] = "Kein ioBroker-Adapter verbunden – Adapter esp32-4848s040 ab 0.4.0 nötig, Display dort eintragen.";
      String e;
      serializeJson(r, e);
      ws->sendTXT(num, e.c_str(), e.length());
    }
  }
}

bool Iob::adapterConnected() const {
  for (uint8_t i = 0; i < MAXC; i++)
    if (roles[i] == R_ADAPTER) return true;
  return false;
}

uint8_t Iob::clientCount() const {
  uint8_t n = 0;
  for (uint8_t i = 0; i < MAXC; i++)
    if (roles[i] != R_NONE) n++;
  return n;
}

const String* Iob::value(const String& id) const {
  auto it = vals.find(id);
  return it == vals.end() ? nullptr : &it->second;
}

String Iob::resolveValue(const String& id, const String& val) const {
  String l = val;
  l.trim();
  l.toLowerCase();
  if (!l.length() || l == "toggle") {
    const String* cur = value(id);
    return cur && isTrue(*cur) ? String("false") : String("true");
  }
  return val;
}

String Iob::set(const String& id, const String& val) {
  if (!validId(id)) return "kein gültiger Datenpunkt";
  if (!adapterConnected()) return "kein ioBroker-Adapter verbunden";
  String v = resolveValue(id, val);
  JsonDocument d;
  d["t"] = "set";
  d["id"] = id;
  d["val"] = v;
  String s;
  serializeJson(d, s);
  sendTo(R_ADAPTER, s);
  setCount++;
  lastSet = id + " = " + v;
  if (wanted(id)) {                     // gleich so anzeigen; die Bestaetigung kommt als "val"
    vals[id] = v;
    if (onValue) onValue(id, v);
  }
  Serial.printf("[iob] setze %s\n", lastSet.c_str());
  return "";
}

void Iob::refreshIds(bool force) {
  std::vector<String> n;
  if (collectIds) collectIds(n);
  std::vector<String> u;
  for (auto& id : n)
    if (validId(id) && std::find(u.begin(), u.end(), id) == u.end()) u.push_back(id);
  std::sort(u.begin(), u.end(), [](const String& a, const String& b) { return strcmp(a.c_str(), b.c_str()) < 0; });
  uint32_t h = 2166136261U;
  for (auto& id : u) h = fnv(h, id);
  if (!force && h == idsHash) return;
  idsHash = h;
  ids = u;
  for (auto it = vals.begin(); it != vals.end();) it = wanted(it->first) ? std::next(it) : vals.erase(it);
  if (!started) return;
  JsonDocument d;
  d["t"] = "ids";
  JsonArray a = d["ids"].to<JsonArray>();
  for (auto& id : ids) a.add(id);
  String s;
  serializeJson(d, s);
  sendTo(R_ADAPTER, s);
}

void Iob::loop(uint32_t now) {
  if (!started) return;
  ws->loop();
  if (now - tIds >= 1000) {            // Dienste/Taster geaendert? (billig, deshalb einfach nachsehen)
    tIds = now;
    refreshIds(false);
  }
  if (!adapterConnected()) return;
  if (sig && now - tSig >= 250) {
    tSig = now;
    String s = sig();
    if (s != lastSig) {
      bool first = !lastSig.length();
      lastSig = s;
      if (!first) pokePending = true;
    }
  }
  if (pokePending && now - tPoke >= 1000) {   // hoechstens 1x je Sekunde
    pokePending = false;
    tPoke = now;
    sendTo(R_ADAPTER, "{\"t\":\"poke\"}");
  }
}

void Iob::statusJson(JsonObject o, uint32_t now) const {
  o["running"] = started;
  o["port"] = wsPort;
  o["adapter"] = adapterConnected();
  o["clients"] = clientCount();
  if (lastAdapterT) o["adapter_ago"] = (now - lastAdapterT) / 1000;
  o["ids"] = (int)ids.size();
  o["values"] = (int)vals.size();
  o["rx"] = rxCount;
  o["sets"] = setCount;
  if (lastSet.length()) o["last_set"] = lastSet;
}
