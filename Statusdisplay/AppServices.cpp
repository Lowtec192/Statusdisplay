// AppServices.cpp - App: Dienste, Seiten, Empfangsliste, Merken, Sensorwerte
// Teil der Klasse App (Screens.h); Aufteilung siehe Kopf von Screens.cpp
#include "Screens.h"
#include "Display.h"
#include "Net.h"
#include "Rss.h"
#include "Json.h"
#include <Preferences.h>
#include "Schedule.h"
#include "Iob.h"
#include <time.h>
#include <algorithm>

// ============================================================ Dienste verwalten
static bool validKey(const String& k) {
  if (k.length() < 1 || k.length() > 24) return false;
  for (unsigned i = 0; i < k.length(); i++) {
    char c = k[i];
    if (!(isalnum((unsigned char)c) || c == '_' || c == '-')) return false;
  }
  return true;
}

void App::resetServices() {
  JsonDocument doc;
  JsonArray a = doc.to<JsonArray>();
  for (const ServiceDef& d : SERVICES) {
    JsonObject o = a.add<JsonObject>();
    o["key"] = d.key;
    o["icon"] = d.icon;
    o["type"] = typeName(d.type);
    o["min"] = d.min;
    o["max"] = d.max;
    o["timeout"] = d.timeout;
  }
  String s;
  serializeJson(doc, s);
  setServices(s, true);
  Serial.println("[svc] Werkseinstellung geladen");
}

String App::setServices(const String& json, bool persist) {
  JsonDocument doc;
  if (deserializeJson(doc, json) != DeserializationError::Ok) return "kein gueltiges JSON";
  JsonArrayConst arr = doc.is<JsonArrayConst>() ? doc.as<JsonArrayConst>() : doc["services"].as<JsonArrayConst>();
  if (arr.isNull()) return "Liste der Dienste fehlt";
  if (arr.size() > MAX_SERVICES) return "hoechstens " + String(MAX_SERVICES) + " Dienste";
  // Seiten (optional): Namen, an/aus, Dauer, Titel einblenden
  PageCfg np[MAX_PAGES];
  for (int i = 0; i < MAX_PAGES; i++) np[i] = pages[i];
  uint16_t nSec = pageSec;
  bool nTitles = pageTitles;
  uint8_t nSep = sepStyle;
  uint8_t nAlign = align;
  if (!doc.is<JsonArrayConst>()) {
    if (doc["pages"].is<JsonArrayConst>()) {
      int i = 0;
      for (JsonObjectConst pg : doc["pages"].as<JsonArrayConst>()) {
        if (i >= MAX_PAGES) break;
        np[i].name = pg["name"] | "";
        np[i].name.trim();
        if (np[i].name.length() > 16) return "Seite " + String(i + 1) + ": Name zu lang (max. 16 Zeichen)";
        np[i].on = pg["on"] | true;
        i++;
      }
    }
    if (doc["page_sec"].is<int>()) nSec = constrain((int)doc["page_sec"], 2, 600);
    if (doc["page_titles"].is<bool>()) nTitles = doc["page_titles"];
    if (doc["separator"].is<int>()) nSep = constrain((int)doc["separator"], 0, 2);
    if (doc["align"].is<int>()) nAlign = constrain((int)doc["align"], 0, 2);
  }
  int perPage[MAX_PAGES + 1] = {0};
  std::vector<ServiceState> neu;
  for (JsonObjectConst o : arr) {
    ServiceState st;
    st.cfg.key = o["key"] | "";
    st.cfg.key.trim();
    if (!validKey(st.cfg.key)) return "ungueltiger Name '" + st.cfg.key + "' (nur a-z, 0-9, _ und -)";
    for (auto& x : neu)
      if (x.cfg.key == st.cfg.key) return "Name '" + st.cfg.key + "' doppelt";
    st.cfg.icon = o["icon"] | "unknown";
    String t = o["type"] | "bar";
    st.cfg.type = t == "text" ? SVC_TEXT : t == "state" ? SVC_STATE : t == "graph" ? SVC_GRAPH : SVC_BAR;
    st.cfg.span = (uint16_t)constrain((int)(o["span"] | 60), 15, 1440);
    st.cfg.min = o["min"] | 0.0f;
    st.cfg.max = o["max"] | 100.0f;
    if (st.cfg.type == SVC_BAR && st.cfg.max == st.cfg.min) return "'" + st.cfg.key + "': min und max gleich";
    long to = o["timeout"] | 0L;
    st.cfg.timeout = (uint32_t)constrain(to, 0L, 604800L);
    st.cfg.page = (uint8_t)constrain((int)(o["page"] | 1), 1, MAX_PAGES);
    if (++perPage[st.cfg.page] > MAX_PER_PAGE) return "Seite " + String(st.cfg.page) + ": hoechstens " + String(MAX_PER_PAGE) + " Dienste";
    st.cfg.dec = (int8_t)constrain((int)(o["dec"] | -1), -1, 3);
    st.cfg.unit = o["unit"] | "";
    if (st.cfg.unit.length() > 8) return "'" + st.cfg.key + "': Einheit zu lang (max. 4 Zeichen)";
    st.cfg.src = o["src"] | "";
    st.cfg.src.trim();
    if (st.cfg.src.length() > 32) return "'" + st.cfg.key + "': Quelle zu lang";
    st.cfg.iob = o["iob"] | "";
    st.cfg.iob.trim();
    if (st.cfg.iob.length()) {
      if (!Iob::validId(st.cfg.iob)) return "'" + st.cfg.key + "': ioBroker-Datenpunkt ungueltig (ohne Leerzeichen, max. " + String(IOB_ID_MAX) + " Zeichen)";
      st.cfg.src = "";                                 // eine Quelle reicht
      String m = o["iob_mode"] | "auto";
      st.cfg.iobMode = IOB_AUTO;
      for (uint8_t k = IOB_AUTO; k <= IOB_INVERT; k++)
        if (m == iobModeName(k)) st.cfg.iobMode = k;
    }
    // vorhandene Werte uebernehmen, wenn der Dienst schon existierte
    for (auto& old : svc)
      if (old.cfg.key == st.cfg.key) {
        st.hasV = old.hasV; st.v = old.v; st.t = old.t; st.s = old.s; st.icon = old.icon;
        st.seen = old.seen; st.everSeen = old.everSeen;
        if (old.cfg.type == SVC_GRAPH && st.cfg.type == SVC_GRAPH && old.cfg.span == st.cfg.span) {
          st.hist = old.hist; st.histT = old.histT; st.acc = old.acc; st.accN = old.accN;   // Verlauf behalten
        }
      }
    // neuer Dienst mit Quelle: vorhandenen Messwert gleich zeigen statt bis zum naechsten Wert "--"
    if (st.cfg.src.length() && !st.everSeen)
      for (auto& sv : sensorVals)
        if (sv.type == st.cfg.src && sv.seen) { st.update(sv.value); st.seen = sv.t; }
    neu.push_back(st);
  }
  svc = neu;
  for (int i = 0; i < MAX_PAGES; i++) pages[i] = np[i];
  pageSec = nSec;
  pageTitles = nTitles;
  sepStyle = nSep;
  align = nAlign;
  for (auto& z : zones)                              // feste Seite (p1..p6) bleibt, sonst neu waehlen
    if (z.page && !pageCount(z.page) && !(z.content.length() == 2 && z.content[0] == 'p')) z.page = 0;
  forceAll();
  if (persist) {
    JsonDocument out;
    servicesJson(out.to<JsonObject>());
    String s;
    serializeJson(out, s);
    Preferences p;
    p.begin("svc", false);
    p.putBytes("cfg", s.c_str(), s.length());          // Blob: kein 4-kB-Limit wie bei Strings
    p.remove("list");
    p.end();
    Serial.printf("[svc] %u Dienste gespeichert\n", (unsigned)svc.size());
  }
  return "";
}

// ============================================================ Eingangsliste MQTT/REST
bool App::svcInput(const String& key, const String& payload, const char* via) {
  bool mapped = false;
  for (auto& st : svc)
    if (key == st.cfg.key) { st.update(payload); mapped = true; }
  uint32_t now = millis();
  String p = payload.length() > 64 ? payload.substring(0, 61) + "..." : payload;
  for (auto& e : inbox)
    if (e.key == key) {
      e.payload = p; e.via = via; e.t = now; e.count++;
      return mapped;
    }
  // hoechstens 32 ungeschuetzte Eintraege; gemerkte und solche mit Dienst werden nie verdraengt
  int loose = 0, old = -1;
  for (size_t i = 0; i < inbox.size(); i++) {
    if (isPinned(pinInbox, inbox[i].key) || hasService(inbox[i].key)) continue;
    loose++;
    if (old < 0 || (int32_t)(inbox[i].t - inbox[old].t) < 0) old = i;
  }
  if (loose >= 32 && old >= 0) inbox.erase(inbox.begin() + old);
  inbox.push_back({key, p, via, now, 1});
  return mapped;
}

void App::inboxJson(JsonObject o) {
  uint32_t now = millis();
  std::vector<const InboxEntry*> l;
  for (auto& e : inbox) l.push_back(&e);
  std::sort(l.begin(), l.end(), [](const InboxEntry* a, const InboxEntry* b) { return a->key < b->key; });
  JsonArray a = o["values"].to<JsonArray>();
  for (auto* e : l) {
    JsonObject v = a.add<JsonObject>();
    v["key"] = e->key;
    v["value"] = e->payload;
    v["via"] = e->via;
    v["count"] = e->count;
    v["seen"] = e->count > 0;
    if (e->count) v["age"] = (now - e->t) / 1000;
    v["mapped"] = hasService(e->key);
    v["pinned"] = isPinned(pinInbox, e->key);
  }
}

void App::inboxClear() {
  std::vector<InboxEntry> keep;
  for (auto& e : inbox) if (isPinned(pinInbox, e.key)) keep.push_back(e);
  inbox = keep;
}

void App::loadPins() {
  Preferences p;
  if (!p.begin("pins", true)) return;
  String s = p.getString("cfg", "");
  p.end();
  JsonDocument d;
  if (!s.length() || deserializeJson(d, s) != DeserializationError::Ok) return;
  pinInbox.clear();
  pinSensor.clear();
  for (JsonVariantConst k : d["inbox"].as<JsonArrayConst>()) pinInbox.push_back(k.as<const char*>());
  for (JsonVariantConst k : d["sensor"].as<JsonArrayConst>()) pinSensor.push_back(k.as<const char*>());
  // gemerkte Eintraege gleich anlegen ("seit Start noch nicht empfangen")
  for (auto& k : pinInbox) inbox.push_back({k, "", "-", 0, 0});
  for (auto& k : pinSensor) { SensorValue v{k, "", 0}; v.seen = false; sensorVals.push_back(v); }
  Serial.printf("[pins] %u Werte, %u Sensorwerte gemerkt\n", (unsigned)pinInbox.size(), (unsigned)pinSensor.size());
}

void App::savePins() {
  JsonDocument d;
  JsonArray a = d["inbox"].to<JsonArray>();
  for (auto& k : pinInbox) a.add(k);
  JsonArray b = d["sensor"].to<JsonArray>();
  for (auto& k : pinSensor) b.add(k);
  String s;
  serializeJson(d, s);
  Preferences p;
  p.begin("pins", false);
  p.putString("cfg", s);
  p.end();
}

bool App::setPin(const String& list, const String& key, bool on) {
  if (!key.length() || key.length() > 40) return false;
  std::vector<String>* v = list == "inbox" ? &pinInbox : list == "sensor" ? &pinSensor : nullptr;
  if (!v) return false;
  bool has = isPinned(*v, key);
  if (on && !has) {
    if (v->size() >= 32) return false;
    v->push_back(key);
  } else if (!on && has) {
    for (size_t i = 0; i < v->size(); i++) if ((*v)[i] == key) { v->erase(v->begin() + i); break; }
  } else {
    return true;                                    // nichts zu tun
  }
  savePins();
  return true;
}

// ============================================================ Feinstaubsensor
int App::sensorInput(JsonVariantConst d) {
  JsonArrayConst vals = d["sensordatavalues"];
  if (vals.isNull()) return -1;
  uint32_t now = millis();
  sensorId = d["esp8266id"] | "";
  sensorFw = d["software_version"] | "";
  sensorT = now;
  int n = 0;
  for (JsonObjectConst v : vals) {
    String type = v["value_type"] | "";
    String val = v["value"].is<const char*>() ? String((const char*)v["value"]) : v["value"].as<String>();
    if (!type.length()) continue;
    // Luftdruck kommt in Pa -> hPa
    if (type.endsWith("pressure") || type.endsWith("pressure_at_sealevel")) {
      float f = val.toFloat();
      if (f > 2000) val = String(f / 100.0f, 1);
    }
    putSensor(type, val, "");
    n++;
  }
  return n;
}

void App::dropSensors(const String& prefix) {
  for (size_t i = sensorVals.size(); i-- > 0;) {
    const String& t = sensorVals[i].type;
    if (t.startsWith(prefix) && !isPinned(pinSensor, t) && !usedAsSrc(t)) sensorVals.erase(sensorVals.begin() + i);
  }
}

void App::putSensor(const String& type, const String& val, const String& label, uint32_t ageSec) {
  uint32_t now = millis() - min<uint32_t>(ageSec, 86400) * 1000UL;   // Alter = Alter der Messung
  bool found = false;
  for (auto& sv : sensorVals)
    if (sv.type == type) { sv.value = val; sv.t = now; sv.seen = true; sv.label = label; found = true; }
  if (!found) {
    int loose = 0, old = -1;                       // gemerkte / als Quelle genutzte nie verdraengen
    for (size_t i = 0; i < sensorVals.size(); i++) {
      if (isPinned(pinSensor, sensorVals[i].type) || usedAsSrc(sensorVals[i].type)) continue;
      loose++;
      if (old < 0 || (int32_t)(sensorVals[i].t - sensorVals[old].t) < 0) old = i;
    }
    if (loose >= 40 && old >= 0) sensorVals.erase(sensorVals.begin() + old);
    SensorValue sv{type, val, now};
    sv.label = label;
    sensorVals.push_back(sv);
  }
  for (auto& st : svc)
    if (st.cfg.src.length() && st.cfg.src == type) st.update(val);
  forceAll();
}

void App::serviceFaults(std::vector<Fault>& out, bool withStale, uint32_t now) const {
  for (auto& st : svc) {
    bool stale = st.stale(now);
    if (st.s == "err" && !stale) out.push_back({"svc:" + st.cfg.key, st.cfg.key + ": Fehler", BEEP_STOERUNG});
    else if (withStale && stale && st.everSeen && st.cfg.timeout > 0)
      out.push_back({"stale:" + st.cfg.key, st.cfg.key + ": keine Daten", BEEP_STOERUNG});
  }
}

void App::setAlarm(const String& text) {
  if (text == alarmText) return;
  alarmText = text;
  alarmW = disp0.textWidth(text.c_str());
  alarmT0 = millis();
  if (text.length()) {                             // laufende Texte wie beim Prio-Text spaeter nochmal
    bool requeued = false;
    for (size_t i = 0; i < zones.size(); i++) {
      Zone& z = zones[i];
      if (!z.tk.on || !zoneIn(prioZones, i)) continue;
      if (!z.tk.it.news && !requeued) { queue.push_front(z.tk.it); requeued = true; }
      z.tk.on = false;
    }
  }
  forceAll();
  net.publish("alarm", text.length() ? text : String(""), true);
  Serial.printf("[app] Alarm %s\n", text.length() ? text.c_str() : "aus");
}

void App::sensorJson(JsonObject o) {
  uint32_t now = millis();
  o["id"] = sensorId;
  o["firmware"] = sensorFw;
  if (sensorT) o["age"] = (now - sensorT) / 1000;
  JsonArray a = o["values"].to<JsonArray>();
  for (auto& sv : sensorVals) {
    JsonObject v = a.add<JsonObject>();
    v["type"] = sv.type;
    v["value"] = sv.value;
    v["seen"] = sv.seen;
    if (sv.seen) v["age"] = (now - sv.t) / 1000;
    v["pinned"] = isPinned(pinSensor, sv.type);
    v["used"] = usedAsSrc(sv.type);
    if (sv.label.length()) v["label"] = sv.label;
  }
}

int App::pageCount(int p) const {
  int n = 0;
  for (auto& s : svc) if (s.cfg.page == p) n++;
  return n;
}

int App::nextPage(int after) const {
  for (int p = after + 1; p <= MAX_PAGES; p++)
    if (pages[p - 1].on && pageCount(p)) return p;
  return 0;
}

void App::servicesJson(JsonObject root) {
  root["page_sec"] = pageSec;
  root["page_titles"] = pageTitles;
  root["separator"] = sepStyle;
  root["align"] = align;
  JsonArray pa = root["pages"].to<JsonArray>();
  for (int i = 0; i < MAX_PAGES; i++) {
    JsonObject p = pa.add<JsonObject>();
    p["name"] = pages[i].name;
    p["on"] = pages[i].on;
  }
  JsonArray a = root["services"].to<JsonArray>();
  for (auto& st : svc) {
    JsonObject o = a.add<JsonObject>();
    o["key"] = st.cfg.key;
    o["icon"] = st.cfg.icon;
    o["type"] = typeName(st.cfg.type);
    o["min"] = st.cfg.min;
    o["max"] = st.cfg.max;
    o["timeout"] = st.cfg.timeout;
    o["page"] = st.cfg.page;
    if (st.cfg.src.length()) o["src"] = st.cfg.src;
    if (st.cfg.iob.length()) {
      o["iob"] = st.cfg.iob;
      o["iob_mode"] = iobModeName(st.cfg.iobMode);
    }
    if (st.cfg.dec >= 0) o["dec"] = st.cfg.dec;
    if (st.cfg.unit.length()) o["unit"] = st.cfg.unit;
    if (st.cfg.type == SVC_GRAPH) o["span"] = st.cfg.span;
  }
}

// ============================================================ ioBroker (Adapter per WebSocket)
const char* App::iobModeName(uint8_t m) {
  static const char* const N[] = {"auto", "value", "text", "status", "invert"};
  return m <= IOB_INVERT ? N[m] : N[0];
}

// Zustand aus einem Text: ok / warn / err, leer = passt nicht
static String iobStatus(const String& v) {
  String l = v;
  l.trim();
  l.toLowerCase();
  static const char* const OK[] = {"ok", "true", "on", "an", "ein", "online", "yes", "ja"};
  static const char* const WARN[] = {"warn", "warning", "warnung"};
  static const char* const ERR[] = {"err", "error", "fehler", "false", "off", "aus", "offline", "no", "nein"};
  for (auto w : OK) if (l == w) return "ok";
  for (auto w : WARN) if (l == w) return "warn";
  for (auto w : ERR) if (l == w) return "err";
  char* end = nullptr;
  double d = strtod(l.c_str(), &end);
  if (l.length() && end && *end == 0) return d != 0 ? "ok" : "err";
  return "";
}

// Gleiche Regeln wie frueher toPayload() im Adapter statusdisplay; der Wert kommt hier immer als Text
// (true/false, Zahl mit Punkt, Text, Objekte als JSON)
bool App::iobPayload(const String& val, uint8_t mode, String& out) {
  JsonDocument d;
  switch (mode) {
    case IOB_TEXT:
      d["t"] = val;
      out = "";
      serializeJson(d, out);
      return true;
    case IOB_STATUS:
    case IOB_INVERT: {
      String s = iobStatus(val);
      if (!s.length()) return false;
      if (mode == IOB_INVERT) s = s == "ok" ? "err" : s == "err" ? "ok" : s;
      out = s;
      return true;
    }
    case IOB_VALUE: {
      String l = val;
      l.trim();
      l.toLowerCase();
      if (l == "true" || l == "false") { out = l == "true" ? "1" : "0"; return true; }
      l.replace(',', '.');
      char* end = nullptr;
      double f = strtod(l.c_str(), &end);
      if (!l.length() || !end || *end != 0 || f != f) return false;
      out = l;
      return true;
    }
    default: {                                     // automatisch
      String l = val;
      l.trim();
      if (!l.length()) { out = "{\"t\":\"\"}"; return true; }
      if (l == "true") { out = "ok"; return true; }
      if (l == "false") { out = "err"; return true; }
      if (l.startsWith("{") || l.startsWith("[")) {   // Objekt aus ioBroker: als Text zeigen
        d["t"] = l;
        out = "";
        serializeJson(d, out);
        return true;
      }
      out = val;
      return true;
    }
  }
}

void App::putIob(const String& id, const String& val) {
  bool any = false;
  for (auto& st : svc) {
    if (st.cfg.iob != id) continue;
    String p;
    if (!iobPayload(val, st.cfg.iobMode, p)) {
      Serial.printf("[iob] %s: Wert '%s' passt nicht zu '%s'\n", st.cfg.key.c_str(), val.c_str(), iobModeName(st.cfg.iobMode));
      continue;
    }
    st.update(p);
    any = true;
  }
  if (any) forceAll();
}

void App::iobIds(std::vector<String>& out) const {
  for (auto& st : svc)
    if (st.cfg.iob.length()) out.push_back(st.cfg.iob);
}

void App::iobFresh(uint32_t now) {
  for (auto& st : svc)
    if (st.cfg.iob.length() && st.everSeen) st.seen = now;
}

String App::pokeSig() const {
  String s = mode + "|" + screen + "|" + String(zones.size() ? zones[0].page : 0) + "|" + prioText + "|" +
             String((int)prioBlink) + String((int)svcOn) + String((int)textOn) + "|" + String(brightOverride) + "|" +
             String((int)curOn) + String((int)schedOff) + String(schedRule) + "|" + String((int)scrollMs) + "|" +
             String((int)timerRunning()) + String((int)timerRinging()) + "|" + alarmText;
  for (auto& z : ownPrio) s += "|" + z.first + "=" + z.second.t;
  return s;
}
