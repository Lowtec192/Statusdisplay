// Screens.cpp
#include "Screens.h"
#include "Display.h"
#include "Net.h"
#include "Rss.h"
#include "Json.h"
#include <Preferences.h>
#include "Schedule.h"
#include <time.h>
#include <algorithm>

static const char* WOCHENTAG[] = {"So", "Mo", "Di", "Mi", "Do", "Fr", "Sa"};   // tm_wday: 0 = Sonntag

// ============================================================ Dienst
void ServiceState::update(const String& payload) {
  String p = payload;
  p.trim();
  hasV = false;
  t = "";
  s = "";
  if (p.startsWith("{")) {
    JsonDocument doc;
    if (deserializeJson(doc, p) == DeserializationError::Ok) {
      if (doc["v"].is<float>()) { v = doc["v"]; hasV = true; }
      if (doc["t"].is<const char*>()) t = (const char*)doc["t"];
      else if (!doc["t"].isNull()) t = doc["t"].as<String>();
      if (doc["s"].is<const char*>()) { s = (const char*)doc["s"]; s.toLowerCase(); }
    }
  } else {
    String l = p;
    l.toLowerCase();
    char* end = nullptr;
    float f = strtof(p.c_str(), &end);
    if (p.length() && end && *end == 0) { v = f; hasV = true; }
    else if (l == "ok" || l == "warn" || l == "err") s = l;
    else if (l == "true" || l == "on") s = "ok";
    else if (l == "false" || l == "off") s = "err";
    else t = p;
  }
  seen = millis();
  everSeen = true;
}

bool ServiceState::stale(uint32_t now) const {
  if (!everSeen) return true;
  return cfg.timeout && msSince(now, seen) > cfg.timeout * 1000UL;
}

String ServiceState::label() const {
  if (t.length()) return t;
  if (!hasV) return "--";
  char b[24];
  float a = fabsf(v);
  if (cfg.dec >= 0) snprintf(b, sizeof b, "%.*f", (int)cfg.dec, v);
  else if (a >= 10000) snprintf(b, sizeof b, "%dk", (int)lroundf(v / 1000));
  else if (a >= 100 || v == (int)v) snprintf(b, sizeof b, "%d", (int)lroundf(v));   // 1013, 6200 (4 Stellen wie "6.2k")
  else snprintf(b, sizeof b, "%.1f", v);
  return String(b) + cfg.unit;
}

// ============================================================ App
App::App(Display& disp, Net& n, Rss& r) : disp0(disp), net(n), rss(r) {
  screenT = millis();
  zones.emplace_back();
  zones[0].id = "M";
  zones[0].d = &disp0;
  zones[0].content = "auto";
}

void App::forceAll() {
  for (auto& z : zones) z.force = true;
}

// ============================================================ Dienste verwalten
static const char* typeName(SvcType t) {
  return t == SVC_BAR ? "bar" : t == SVC_TEXT ? "text" : "state";
}

static bool validKey(const String& k) {
  if (k.length() < 1 || k.length() > 24) return false;
  for (unsigned i = 0; i < k.length(); i++) {
    char c = k[i];
    if (!(isalnum((unsigned char)c) || c == '_' || c == '-')) return false;
  }
  return true;
}

void App::begin() {
  Preferences p;
  p.begin("svc", true);
  String s;
  size_t bl = p.getBytesLength("cfg");               // neues Format (Blob, Dienste + Seiten)
  if (bl) {
    std::vector<char> buf(bl + 1, 0);
    p.getBytes("cfg", buf.data(), bl);
    s = buf.data();
  } else {
    s = p.getString("list", "");                     // altes Format: nur Liste
  }
  p.end();
  p.begin("app", true);
  svcOn = p.getBool("svcOn", true);
  textOn = p.getBool("textOn", true);
  String pt = p.getString("prio", "");
  bool pb = p.getBool("prioBlink", false);
  String zp = p.getString("zprio", "");
  p.end();
  loadScenes();
  if (pt.length()) setPrio(pt, pb);
  if (zp.length()) {                               // eigene Prio-Texte je Display
    JsonDocument d;
    if (deserializeJson(d, zp) == DeserializationError::Ok) {
      for (JsonPair kv : d.as<JsonObject>()) {
        OwnPrio o;
        o.t = kv.value()["t"] | "";
        o.blink = kv.value()["b"] | false;
        o.w = disp0.textWidth(o.t.c_str());
        o.t0 = millis();
        if (o.t.length()) ownPrio[String(kv.key().c_str())] = o;
      }
    }
  }
  if (s.length() && setServices(s, false).length() == 0) {
    Serial.printf("[svc] %u Dienste aus dem Flash\n", (unsigned)svc.size());
  } else {
    resetServices();
  }
  loadPins();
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
    st.cfg.type = t == "text" ? SVC_TEXT : t == "state" ? SVC_STATE : SVC_BAR;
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
    // vorhandene Werte uebernehmen, wenn der Dienst schon existierte
    for (auto& old : svc)
      if (old.cfg.key == st.cfg.key) {
        st.hasV = old.hasV; st.v = old.v; st.t = old.t; st.s = old.s;
        st.seen = old.seen; st.everSeen = old.everSeen;
      }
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
    if (st.cfg.dec >= 0) o["dec"] = st.cfg.dec;
    if (st.cfg.unit.length()) o["unit"] = st.cfg.unit;
  }
}

void App::onMessage(const String& sub, const String& payload) {
  if (sub.startsWith("svc/")) {
    svcInput(sub.substring(4), payload, "MQTT");
  } else if (sub == "text") {
    addText(payload);
  } else if (sub == "cmd/brightness") {
    int v = payload.toInt();
    brightOverride = v < 0 ? -1 : constrain(v, 0, 15);
  } else if (sub == "cmd/mode") {
    String m = payload;
    m.trim();
    m.toLowerCase();
    if (m == "auto" || m == "clock" || m == "overview" || m == "news" || m == "off") {
      mode = m;                       // Ein/Aus erledigt updatePower()
    }
  } else if (sub == "cmd/schedule") {
    JsonDocument doc;
    if (deserializeJson(doc, payload) == DeserializationError::Ok) {
      String err = schedule.fromJson(doc.as<JsonVariantConst>());
      if (err.length()) Serial.printf("[sched] abgelehnt: %s\n", err.c_str());
      else schedule.save();
    }
  } else if (sub == "cmd/services") {
    String err = setServices(payload);
    if (err.length()) Serial.printf("[svc] abgelehnt: %s\n", err.c_str());
  } else if (sub == "cmd/beep") {                 // "ack" = quittieren, sonst Ton: info/ok/fehler/stoerung/alarm
    String p = payload;
    p.trim();
    if (p == "ack" || p == "quit") {
      alerts.ack();
      beeper.stop();
    } else if (uint8_t b = beepFromName(p)) {
      if (alerts.sound) alerts.sound(b);
    }
  } else if (sub == "cmd/scenes") {
    String err = setScenes(payload);
    if (err.length()) Serial.printf("[scene] abgelehnt: %s\n", err.c_str());
  } else if (sub == "cmd/rss") {
    rss.configure(payload);
  } else if (sub == "cmd/rss_refresh") {
    rss.refresh();
  } else if (sub == "cmd/clear") {            // wartende/laufende Lauftexte verwerfen
    queue.clear();
    for (auto& z : zones) if (z.tk.on) endTick(z);
  } else if (sub == "cmd/prio_clear") {            // leer/1: gemeinsamer, "alle": auch die eigenen, sonst ein Display
    String z = payload;
    z.trim();
    String l = z;
    l.toLowerCase();
    if (l == "alle" || l == "all" || l == "*") {
      setPrio("", false);
      if (!ownPrio.empty()) { ownPrio.clear(); saveZonePrio(); }
    } else if (z.length() && l != "1" && l != "true") {
      String err = setZonePrio(z, "", false);
      if (err.length()) Serial.printf("[app] %s\n", err.c_str());
    } else {
      setPrio("", false);
    }
  } else if (sub == "cmd/enable") {           // {"services":true,"text":false,"rss":true}
    JsonDocument doc;
    if (deserializeJson(doc, payload) == DeserializationError::Ok) {
      if (doc["services"].is<bool>()) svcOn = doc["services"];
      if (doc["text"].is<bool>()) {
        textOn = doc["text"];
        if (!textOn) {
          queue.clear();
          for (auto& z : zones) if (z.tk.on && !z.tk.it.news) endTick(z);
        }
      }
      if (doc["rss"].is<bool>()) rss.configure(doc["rss"].as<bool>() ? "{\"enabled\":true}" : "{\"enabled\":false}");
      saveFlags();
    }
  }
  forceAll();
}

void App::addText(const String& payload) {
  TextItem it{payload, TEXT_REPEAT, false};
  it.s.trim();
  bool blink = false;
  if (it.s.startsWith("{")) {
    JsonDocument doc;
    if (deserializeJson(doc, it.s) != DeserializationError::Ok) return;
    it.s = doc["text"] | "";
    it.s.trim();
    it.rep = doc["repeat"] | TEXT_REPEAT;
    it.prio = doc["prio"] | false;
    blink = doc["blink"] | false;
    String zone = doc["zone"].isNull() ? String("") : doc["zone"].as<String>();
    if (it.prio && zone.length()) {    // eigener Prio-Text fuer ein Display
      String err = setZonePrio(zone, it.s, blink);
      if (err.length()) Serial.printf("[app] Prio-Text abgelehnt: %s\n", err.c_str());
      return;
    }
  }
  if (it.prio) {                       // Prio: dauerhaft; leerer Text beendet ihn
    setPrio(it.s, blink);
    return;
  }
  if (!it.s.length() || !textOn) return;
  it.rep = max(1, it.rep);
  if ((int)queue.size() < TEXT_QUEUE) queue.push_back(it);
}

void App::setPrio(const String& text, bool blink) {
  String t = text;
  t.trim();
  if (t.length() > 300) t = t.substring(0, 300);
  if (t.length() && t != prioText && onPrio) onPrio();
  prioText = t;
  prioBlink = blink && t.length();
  prioW = disp0.textWidth(prioText.c_str());
  prioT0 = millis();
  bool requeued = false;
  for (size_t i = 0; i < zones.size(); i++) {
    Zone& z = zones[i];
    if (!z.tk.on || !prioText.length() || !zoneIn(prioZones, i)) continue;
    if (!z.tk.it.news && !requeued) {  // laufenden Lauftext spaeter nochmal zeigen
      queue.push_front(z.tk.it);
      requeued = true;
    }
    z.tk.on = false;
  }
  forceAll();
  saveFlags();
  Serial.printf("[app] Prio-Text %s\n", prioText.length() ? prioText.c_str() : "beendet");
}

void App::saveFlags() {
  Preferences p;
  p.begin("app", false);
  p.putBool("svcOn", svcOn);
  p.putBool("textOn", textOn);
  p.putString("prio", prioText);
  p.putBool("prioBlink", prioBlink);
  p.end();
}

// ============================================================ Zonen / Verbund
// Liste enthaelt die Zone? "*" = alle. Steht keine vorhandene Zone in der Liste, gilt Zone 0.
bool App::zoneIn(const std::vector<String>& list, size_t i) const {
  bool any = false;
  for (auto& x : list) {
    if (x == "*" || x == zones[i].id) return true;
    for (auto& z : zones) if (z.id == x) any = true;
  }
  return i == 0 && !any;
}

bool App::setupActive() const { return net.apActive() && !net.everConnected(); }

bool App::zonePrioActive(size_t i) const {
  return (prioActive() && zoneIn(prioZones, i)) || ownPrio.count(zones[i].id) > 0;
}

bool App::covered(size_t i) const {
  return (i == 0 && setupActive()) || zonePrioActive(i);
}

// Zeitplan "aus": ein Prio-Text weckt (wenn erlaubt) nur die Displays, auf denen er steht
bool App::zoneOn(size_t i) const {
  return baseOn && !(schedOff && !(zonePrioActive(i) && schedule.prioWake));
}

static bool sameCI(String a, String b) {
  a.toLowerCase();
  b.toLowerCase();
  return a == b;
}

String App::resolveZone(const String& zone) const {
  String s = zone;
  s.trim();
  if (!s.length()) return "";
  if (sameCI(s, "M") || sameCI(s, "master") || s == "0") return "M";
  if (link && link->role == ROLE_MASTER)
    for (auto& sl : link->slaves)
      if (sameCI(sl.serial, s) || sameCI(sl.name, s)) return sl.serial;
  return "";
}

void App::stopTicksFor(size_t i) {
  Zone& z = zones[i];
  if (!z.tk.on) return;
  if (!z.tk.it.news) queue.push_front(z.tk.it);   // laufenden Lauftext spaeter nochmal zeigen
  z.tk.on = false;
}

String App::setZonePrio(const String& zone, const String& text, bool blink) {
  if (!link || link->role != ROLE_MASTER) return "eigene Prio-Texte je Display gibt es nur am Master eines Verbunds";
  String id = resolveZone(zone);
  if (!id.length() && !text.length())              // Slave inzwischen entfernt: Text trotzdem loeschen koennen
    for (auto& kv : ownPrio) if (sameCI(kv.first, zone)) id = kv.first;
  if (!id.length()) return "unbekanntes Display: " + zone;
  String t = text;
  t.trim();
  if (t.length() > 300) t = t.substring(0, 300);
  auto it = ownPrio.find(id);
  if (!t.length()) {
    if (it == ownPrio.end()) return "";
    ownPrio.erase(it);
  } else {
    bool fresh = it == ownPrio.end() || it->second.t != t;
    if (fresh && onPrio) onPrio();
    OwnPrio& o = ownPrio[id];
    if (fresh) o.t0 = millis();
    o.t = t;
    o.blink = blink;
    o.w = disp0.textWidth(t.c_str());
    for (size_t i = 0; i < zones.size(); i++) if (zones[i].id == id) stopTicksFor(i);
  }
  forceAll();
  saveZonePrio();
  Serial.printf("[app] Prio-Text %s: %s\n", id.c_str(), t.length() ? t.c_str() : "beendet");
  return "";
}

void App::saveZonePrio() {
  JsonDocument d;
  for (auto& kv : ownPrio) {
    JsonObject o = d[kv.first].to<JsonObject>();
    o["t"] = kv.second.t;
    if (kv.second.blink) o["b"] = true;
  }
  String s;
  serializeJson(d, s);
  Preferences p;
  p.begin("app", false);
  p.putString("zprio", ownPrio.empty() ? String("") : s);
  p.end();
}

bool App::tickerRunning() const {
  for (auto& z : zones) if (z.tk.on) return true;
  return false;
}

String App::zoneName(int i) const {
  if (i == 0) return link && link->role == ROLE_MASTER ? String("Master") : String("Display");
  if (link && i - 1 < (int)link->slaves.size()) return link->slaves[i - 1].name;
  return zones[i].id;
}

// Zonen an die Slave-Liste anpassen (Reihenfolge = Liste im Master)
void App::syncZones() {
  zonesRev = link ? link->rev : 0;
  std::vector<Zone> nz;
  nz.push_back(std::move(zones[0]));
  if (link && link->role == ROLE_MASTER) {
    for (auto& s : link->slaves) {
      Zone z;
      bool found = false;
      for (size_t k = 1; k < zones.size(); k++)
        if (zones[k].id == s.serial && zones[k].own && zones[k].own->modules() == s.modules) {
          z = std::move(zones[k]);
          found = true;
          break;
        }
      if (!found) {
        z.id = s.serial;
        z.own.reset(new Display(s.modules));
        z.d = z.own.get();
        z.content = "";
      }
      nz.push_back(std::move(z));
    }
  }
  zones = std::move(nz);
  stepIdx = -1;                                  // Szenen neu starten, damit neue Zonen Inhalt bekommen
  forceAll();
}

// Was zeigt welche Zone? Modus clock/overview/news gilt fuer alle, sonst Szenen bzw. Standard
void App::planZones(uint32_t now) {
  String forced = mode == "clock" ? "clock" : mode == "overview" ? "pages" : mode == "news" ? "news" : "";
  bool scenes = !forced.length() && link && link->role == ROLE_MASTER && !steps.empty();
  if (!scenes) {
    stepIdx = -1;
    for (size_t i = 0; i < zones.size(); i++) {
      setContent(zones[i], forced.length() ? forced : String(i == 0 ? "auto" : "clock"), now);
      zones[i].newsLeft = -1;
    }
    return;
  }
  if (stepIdx < 0 || stepIdx >= (int)steps.size()) startStep(0, now);
  else if (stepDone(now)) startStep((stepIdx + 1) % steps.size(), now);
}

static String stepContent(const SceneStep& st, const String& id, bool zero) {
  for (auto& kv : st.c) if (kv.first == id) return kv.second;
  return zero ? "auto" : "clock";
}

void App::startStep(int k, uint32_t now) {
  stepIdx = k;
  stepT0 = now;
  const SceneStep& st = steps[k];
  for (size_t i = 0; i < zones.size(); i++) {
    Zone& z = zones[i];
    String c = stepContent(st, z.id, i == 0);
    if (c == "auto" && i) c = "clock";
    if (c == z.content && c == "pages") z.content = "";   // naechster Durchlauf -> naechste Seite
    setContent(z, c, now);
    z.newsLeft = (st.untilText && c == "news") ? 1 : -1;
    z.force = true;
  }
}

bool App::stepDone(uint32_t now) {
  const SceneStep& st = steps[stepIdx];
  uint32_t el = now - stepT0;
  if (!st.untilText) return el >= st.sec * 1000UL;
  bool any = false, running = false;
  for (size_t i = 0; i < zones.size(); i++) {
    const Zone& z = zones[i];
    if (covered(i)) continue;                    // Prio/Setup verdeckt die Zone
    if (z.tk.on) { any = running = true; continue; }
    if (z.content == "news" && rss.hasItems()) {
      any = true;
      if (z.newsLeft > 0) running = true;
    }
  }
  if (!any) return el >= st.sec * 1000UL;        // kein Text im Schritt: feste Dauer
  if (el > 300000UL) return true;                // Sicherheitsgrenze 5 min
  return !running && el >= 500;
}

void App::setContent(Zone& z, const String& c, uint32_t now) {
  if (c == z.content) return;
  z.content = c;
  z.force = true;
  if (z.tk.on && z.tk.it.news && c != "news") endTick(z);   // Schlagzeile abbrechen
  if (c == "pages") {
    int n = nextPage(z.page);
    z.page = n ? n : nextPage(0);
    z.pageT0 = now;
  } else if (c.length() == 2 && c[0] == 'p') {
    z.page = c[1] - '0';
    z.pageT0 = now;
  }
}

// wartende Lauftexte starten: auf allen Text-Zonen gleichzeitig, sobald dort nichts mehr laeuft
void App::feedQueue(uint32_t now) {
  if (queue.empty()) return;
  std::vector<size_t> tgt;
  for (size_t i = 0; i < zones.size(); i++) {
    if (!zoneIn(textZones, i) || covered(i)) continue;
    if (zones[i].tk.on) return;
    tgt.push_back(i);
  }
  if (tgt.empty()) return;
  TextItem it = queue.front();
  queue.pop_front();
  for (size_t i : tgt) startTick(zones[i], it, now);
}

void App::drawLoop(Zone& z, const String& s, int w, uint32_t t0, uint32_t now, bool blink) {
  z.d->loopText(s.c_str(), w, now - t0, blink, SCROLL_MS);
  if (!z.out.text || z.out.t0 != t0 || z.out.blink != blink || z.out.rep || z.out.s != s) {
    z.out.text = true;
    z.out.s = s;
    z.out.w = w;
    z.out.t0 = t0;
    z.out.blink = blink;
    z.out.rep = 0;
  }
}

// Auto-Wechsel des Einzelgeraets (Zone 0): Uhr -> Uebersicht -> News -> Uhr ...
// Gibt "clock"/"overview" zurueck oder "" wenn eine Schlagzeile gestartet wurde
String App::autoStep(Zone& z, uint32_t now) {
  uint32_t dur = (screen == "clock" ? CLOCK_SEC : pageSec) * 1000UL;
  if (screen == "overview" && now - screenT > dur && nextPage(z.page)) {
    z.page = nextPage(z.page);                     // naechste Seite der Uebersicht
    z.pageT0 = screenT = now;
    z.force = true;
  } else if (screen == "news" || now - screenT > dur) {
    String order[3];
    int cnt = 0;
    order[cnt++] = "clock";
    if (svcOn && nextPage(0)) order[cnt++] = "overview";
    if (rss.active() && rss.hasItems()) order[cnt++] = "news";
    int i = -1;
    for (int k = 0; k < cnt; k++) if (order[k] == screen) i = k;
    String nxt = order[(i + 1) % cnt];
    screenT = now;
    z.force = true;
    if (nxt == "news" && startNews(z, now)) {
      screen = "news";
      return "";
    }
    screen = (nxt == "news") ? "clock" : nxt;
    if (screen == "overview") { z.page = nextPage(0); z.pageT0 = now; }
  }
  return screen == "news" ? String("clock") : screen;
}

void App::update() {
  uint32_t now = millis();
  if (link && link->rev != zonesRev) syncZones();
  updatePower();
  if (curOn) {                         // aus: Modus "off" oder Zeitplan
    planZones(now);
    feedQueue(now);
    for (size_t i = 0; i < zones.size(); i++) drawZone(i, now);
  } else {                             // Master dunkel: nur Slaves zeichnen, die ihr Prio-Text weckt
    for (size_t i = 1; i < zones.size(); i++) if (zoneOn(i)) drawZone(i, now);
  }
  publish(now);
}

void App::drawZone(size_t i, uint32_t now) {
  Zone& z = zones[i];
  Display& d = *z.d;
  // Noch nie mit dem WLAN verbunden und Setup-Hotspot an: Zugangsdaten anzeigen
  if (i == 0 && setupActive()) {
    String m = net.setupText();
    if (m != setupMsg) { setupMsg = m; setupW = d.textWidth(m.c_str()); }
    drawLoop(z, setupMsg, setupW, 0, now, false);
    return;
  }
  // Geruchsalarm vor eigenem Prio-Text des Displays vor gemeinsamem Prio-Text; alle verdraengen den Rest
  if (alarmText.length() && zoneIn(prioZones, i)) {
    drawLoop(z, alarmText, alarmW, alarmT0, now, true);
    return;
  }
  auto op = ownPrio.find(z.id);
  if (op != ownPrio.end()) {
    drawLoop(z, op->second.t, op->second.w, op->second.t0, now, op->second.blink);
    return;
  }
  if (prioText.length() && zoneIn(prioZones, i)) {
    drawLoop(z, prioText, prioW, prioT0, now, prioBlink);
    return;
  }
  if (z.tk.on) {
    drawTick(z, now);
    return;
  }
  String c = z.content;
  if (c == "auto") {
    c = autoStep(z, now);
    if (!c.length()) {                             // Schlagzeile gestartet
      drawTick(z, now);
      return;
    }
  }
  if (c == "news") {
    bool wait = !queue.empty() && zoneIn(textZones, i);   // Lauftext hat Vorrang
    if (z.newsLeft != 0 && !wait && startNews(z, now)) {
      if (z.newsLeft > 0) z.newsLeft--;
      drawTick(z, now);
      return;
    }
    c = z.newsLeft == 0 ? "blank" : "clock";       // durch und wartet / noch keine Schlagzeilen
  }
  if (c == "pages") {
    if (!z.page || !pageCount(z.page)) { z.page = nextPage(0); z.pageT0 = now; z.force = true; }
    else if (now - z.pageT0 > pageSec * 1000UL) {
      int n = nextPage(z.page);
      z.page = n ? n : nextPage(0);
      z.pageT0 = now;
      z.force = true;
    }
  }
  bool ov = c == "pages" || c == "overview" || (c.length() == 2 && c[0] == 'p');
  // Seitenname: die ersten 700 ms einer Seite oefter neu zeichnen, damit der Wechsel puenktlich ist
  if (ov && pageTitles && now - z.pageT0 < 800) z.force = true;
  // statische Bildschirme nur alle 250 ms neu zeichnen (Blinken)
  if (!z.force && (int32_t)(now - z.redrawT) < 0) return;
  z.force = false;
  z.redrawT = now + 250;
  z.out.text = false;
  d.clear();
  if (c == "clock") drawClock(d);
  else if (ov) drawOverview(d, z.page, z.pageT0, now);
  if (i == 0) drawConn(d, now);
}

// Slave-Zonen: Bild fuer die Vorschau fertig machen und per Funk senden
void App::publish(uint32_t now) {
  for (size_t i = 1; i < zones.size(); i++) {
    Zone& z = zones[i];
    z.d->show();
    if (link && i - 1 < link->slaves.size() && link->slaves[i - 1].serial == z.id)
      link->push(i - 1, *z.d, z.out, curBright < 0 ? 0 : curBright, zoneOn(i), now);
  }
}

// ------------------------------------------------------------ Szenen speichern/laden
static bool validContent(const String& c, bool zero) {
  if (c == "clock" || c == "pages" || c == "news" || c == "blank") return true;
  if (c == "auto") return zero;
  return c.length() == 2 && c[0] == 'p' && c[1] >= '1' && c[1] <= '0' + MAX_PAGES;
}

static bool validZoneId(const String& id) {
  if (id == "M" || id == "*") return true;
  if (id.length() != 6) return false;
  for (unsigned i = 0; i < 6; i++) if (!isxdigit((unsigned char)id[i])) return false;
  return true;
}

String App::setScenes(const String& json, bool persist) {
  JsonDocument doc;
  if (deserializeJson(doc, json) != DeserializationError::Ok) return "kein gueltiges JSON";
  JsonVariantConst root = doc.as<JsonVariantConst>();
  std::vector<SceneStep> ns;
  JsonArrayConst a = root["steps"].as<JsonArrayConst>();
  if (!root["steps"].isNull() && !root["steps"].is<JsonArrayConst>())
    return "steps muss eine Liste sein";
  if (a.size() > MAX_STEPS) return "maximal " + String(MAX_STEPS) + " Schritte";
  for (JsonObjectConst o : a) {
    SceneStep st;
    String u = o["until"] | "time";
    st.untilText = u == "text";
    int sec = o["sec"] | 10;
    if (sec < 1 || sec > 3600) return "Dauer: 1..3600 s";
    st.sec = sec;
    for (JsonPairConst kv : o["c"].as<JsonObjectConst>()) {
      String id = kv.key().c_str();
      id.toUpperCase();
      String c = kv.value().as<String>();
      if (!validZoneId(id) || id == "*") return "unbekannte Zone: " + id;
      if (!validContent(c, id == "M")) return "unbekannter Inhalt: " + c;
      if (st.c.size() < 1 + LINK_MAX_SLAVES) st.c.push_back({id, c});
    }
    ns.push_back(st);
  }
  auto list = [](JsonVariantConst v, std::vector<String>& out, const char* def) -> bool {
    out.clear();
    if (v.isNull()) { out.push_back(def); return true; }
    if (!v.is<JsonArrayConst>()) return false;
    for (JsonVariantConst x : v.as<JsonArrayConst>()) {
      String id = x.as<String>();
      id.toUpperCase();
      if (!validZoneId(id)) return false;
      if (out.size() < 2 + LINK_MAX_SLAVES) out.push_back(id);
    }
    return true;
  };
  std::vector<String> np, nt;
  if (!list(root["prio"], np, "*")) return "prio: Liste von Zonen";
  if (!list(root["text"], nt, "M")) return "text: Liste von Zonen";
  steps = ns;
  prioZones = np;
  textZones = nt;
  stepIdx = -1;
  forceAll();
  if (persist) {
    String out;
    JsonDocument sd;
    JsonObject so = sd.to<JsonObject>();
    scenesJson(so);
    so.remove("zones");
    so.remove("pages");
    serializeJson(sd, out);
    Preferences p;
    p.begin("scenes", false);
    p.putString("cfg", out);
    p.end();
  }
  return "";
}

void App::loadScenes() {
  Preferences p;
  if (!p.begin("scenes", true)) return;
  String s = p.getString("cfg", "");
  p.end();
  if (s.length() && setScenes(s, false).length()) Serial.println("[scene] gespeicherte Szenen ungueltig");
}

void App::scenesJson(JsonObject o) {
  JsonArray a = o["steps"].to<JsonArray>();
  for (auto& st : steps) {
    JsonObject x = a.add<JsonObject>();
    x["until"] = st.untilText ? "text" : "time";
    x["sec"] = st.sec;
    JsonObject c = x["c"].to<JsonObject>();
    for (auto& kv : st.c) c[kv.first] = kv.second;
  }
  JsonArray pa = o["prio"].to<JsonArray>();
  for (auto& x : prioZones) pa.add(x);
  JsonArray ta = o["text"].to<JsonArray>();
  for (auto& x : textZones) ta.add(x);
  JsonArray za = o["zones"].to<JsonArray>();
  for (size_t i = 0; i < zones.size(); i++) {
    JsonObject x = za.add<JsonObject>();
    x["id"] = zones[i].id;
    x["name"] = zoneName(i);
    x["w"] = zones[i].d->W;
  }
  JsonArray pg = o["pages"].to<JsonArray>();
  for (int p = 1; p <= MAX_PAGES; p++) {
    JsonObject x = pg.add<JsonObject>();
    x["n"] = p;
    x["name"] = pages[p - 1].name;
    x["count"] = pageCount(p);
  }
}


// Zeitplan auswerten: Helligkeit setzen und Display ein-/ausschalten
void App::updatePower() {
  Schedule::Result r{false, schedule.day, -1};
  struct tm t;
  if (localNow(t)) r = schedule.eval(t);          // ohne Uhrzeit: Grundhelligkeit, an
  schedOff = r.off;
  schedRule = r.rule;
  baseOn = mode != "off";
  if (holdDark) {                                  // ruhiger Start: erst mit gueltiger Uhrzeit (max. 60 s)
    if (timeValid() || millis() > 60000) holdDark = false;
    else baseOn = false;
  }
  bool on = zoneOn(0);
  if (on != curOn) {
    curOn = on;
    disp0.power(on);
    forceAll();
    Serial.printf("[app] Display %s\n", on ? "an" : (mode == "off" ? "aus (Modus)" : "aus (Zeitplan)"));
  }
  int b = brightOverride >= 0 ? brightOverride : r.bright;
  if (b != curBright) {
    curBright = b;
    disp0.brightness(b);
  }
}

void App::stateJson(JsonObject o) {
  uint32_t now = millis();
  o["mode"] = mode;
  const Zone& z0 = zones[0];
  o["screen"] = zonePrioActive(0) ? String("prio")
              : z0.tk.on ? (z0.tk.it.news ? String("news") : String("text"))
              : (mode == "auto" ? (z0.content == "auto" ? screen : z0.content) : mode);
  o["brightness"] = curBright;
  o["bright_auto"] = brightOverride < 0;
  o["on"] = curOn;
  o["sched_off"] = schedOff;
  o["sched_rule"] = schedRule;
  o["page"] = z0.page;
  if (z0.page >= 1 && z0.page <= MAX_PAGES) o["page_name"] = pages[z0.page - 1].name;
  o["ticker"] = z0.tk.on ? z0.tk.it.s : String("");
  o["prio"] = prioText;
  if (alarmText.length()) o["alarm"] = alarmText;
  o["prio_blink"] = prioBlink;
  o["services_on"] = svcOn;
  o["text_on"] = textOn;
  o["queue"] = (int)queue.size();
  if (zones.size() > 1 || (link && link->role == ROLE_MASTER)) {
    JsonArray za = o["zones"].to<JsonArray>();
    for (size_t i = 0; i < zones.size(); i++) {
      const Zone& z = zones[i];
      JsonObject x = za.add<JsonObject>();
      x["id"] = z.id;
      x["name"] = zoneName(i);
      x["w"] = z.d->W;
      x["content"] = z.content;
      x["show"] = covered(i) ? (setupActive() && i == 0 ? "setup" : "prio")
                : z.tk.on ? (z.tk.it.news ? "news" : "text") : z.content.c_str();
      if (z.page) x["page"] = z.page;
      auto op = ownPrio.find(z.id);
      if (op != ownPrio.end()) {
        x["prio"] = op->second.t;
        if (op->second.blink) x["prio_blink"] = true;
      }
      if (!zoneOn(i)) x["dark"] = true;
      if (link && i > 0 && i - 1 < link->slaves.size()) x["online"] = link->online(link->slaves[i - 1], now);
    }
    o["scene_step"] = stepIdx;
    o["scene_steps"] = (int)steps.size();
    if (stepIdx >= 0) o["scene_el"] = (now - stepT0) / 1000;
  }
  JsonArray a = o["services"].to<JsonArray>();
  for (size_t i = 0; i < svc.size(); i++) {
    JsonObject s = a.add<JsonObject>();
    s["key"] = svc[i].cfg.key;
    s["icon"] = svc[i].cfg.icon;
    s["type"] = typeName(svc[i].cfg.type);
    if (svc[i].cfg.src.length()) s["src"] = svc[i].cfg.src;
    s["page"] = svc[i].cfg.page;
    s["label"] = svc[i].label();
    if (svc[i].hasV) s["v"] = svc[i].v;
    s["s"] = svc[i].s;
    s["stale"] = svc[i].stale(now);
    if (svc[i].everSeen) s["age"] = (now - svc[i].seen) / 1000;
  }
}

// ------------------------------------------------------------ Uhr
void App::drawClock(Display& d) {
  struct tm t;
  if (!localNow(t)) {
    d.textCenter("--:--", 0, d.W);
    return;
  }
  char hh[3], mm[3], date[16], full[8];
  snprintf(hh, sizeof hh, "%02d", t.tm_hour);
  snprintf(mm, sizeof mm, "%02d", t.tm_min);
  snprintf(full, sizeof full, "%s:%s", hh, mm);
  snprintf(date, sizeof date, "%s %d.%d.", WOCHENTAG[t.tm_wday], t.tm_mday, t.tm_mon + 1);
  int w1 = d.textWidth(full);
  int x = (d.W - (w1 + 8 + d.textWidth(date))) / 2;
  int xh = d.text(hh, x);
  if (t.tm_sec % 2 == 0) d.text(":", xh);
  d.text(mm, xh + d.textWidth(":") + 1);    // Minuten stehen immer an derselben Stelle
  d.text(date, x + w1 + 8);
}

// ------------------------------------------------------------ Uebersicht
void App::drawOverview(Display& d, int page, uint32_t pageT0, uint32_t now) {
  if (!page) page = nextPage(0);
  if (!page) {                                         // alle Seiten aus/leer: erste mit Diensten
    for (int p = 1; p <= MAX_PAGES && !page; p++) if (pageCount(p)) page = p;
    if (!page) return;
  }
  const PageCfg& pc = pages[page - 1];
  if (pageTitles && pc.name.length() && now - pageT0 < 700) {   // Seitenname kurz einblenden
    d.textCenter(pc.name.c_str(), 0, d.W);
    return;
  }
  std::vector<ServiceState*> list;
  for (auto& s : svc) if (s.cfg.page == page) list.push_back(&s);
  int n = list.size();
  if (!n) return;
  int sw = d.W / n;
  bool blinkFast = (now / 250) % 2;
  bool blinkSlow = (now / 500) % 2;
  for (int i = 0; i < n; i++) {
    ServiceState& s = *list[i];
    int slotEnd = (i + 1) * sw - 1;                           // letzte Spalte des Feldes
    int x0 = i * sw + ((sepStyle && i) ? 1 : 0);              // mit Trenner: 1 px Abstand zum Strich
    bool stale = s.stale(now);
    if (s.s == "err" && !stale && !blinkFast) continue;        // ganzes Feld blinkt
    bool showIcon = !(s.s == "warn" && !stale && !blinkSlow);
    int iw = Display::iconWidth(s.cfg.icon.c_str());
    int cx = x0 + iw + 2;
    int cr = slotEnd - 2;                                     // letzte nutzbare Spalte
    int cw = cr - cx + 1;
    if (s.cfg.type == SVC_TEXT && !stale) {
      // Lesbarkeit zuerst: grosse Schrift mit Icon > grosse Schrift ohne Icon > Minischrift mit Icon > Minischrift
      String l = s.label();
      const char* lc = l.c_str();
      int w5 = d.textWidth(lc, F5), w3 = d.textWidth(lc, F3);
      int full = cr - x0 + 1;                                 // ganzes Feld
      // Ausrichtung im verfuegbaren Bereich [left..cr]: 0 rechts, 1 mittig, 2 links (direkt am Icon)
      auto place = [&](int w, int left) { return align == 0 ? cr - w + 1 : align == 1 ? left + (cr - left + 1 - w) / 2 : left; };
      if (w5 <= cw) {
        if (showIcon) d.icon(s.cfg.icon.c_str(), x0);
        d.text(lc, place(w5, cx), F5);
      } else if (w5 <= full) {
        d.text(lc, place(w5, x0), F5);
      } else if (w3 <= cw) {
        if (showIcon) d.icon(s.cfg.icon.c_str(), x0);
        d.text(lc, place(w3, cx), F3);
      } else {
        d.text(lc, x0, F3);                                   // notfalls abgeschnitten
        d.fillRect(cr + 1, 0, slotEnd - cr, 8, false);
      }
      continue;
    }
    if (showIcon) d.icon(s.cfg.icon.c_str(), x0);
    if (cw < 3) continue;
    if (stale) {                                              // veraltet: gepunktete Linie
      for (int x = cx; x <= cr; x += 2) d.pixel(x, 4);
      continue;
    }
    switch (s.cfg.type) {
      case SVC_BAR: {
        float p = 0;
        if (s.hasV && s.cfg.max != s.cfg.min) p = (s.v - s.cfg.min) / (s.cfg.max - s.cfg.min);
        p = constrain(p, 0.0f, 1.0f);
        d.rect(cx, 1, cw, 6);
        int fw = (int)((cw - 2) * p + 0.5f);
        if (fw) d.fillRect(cx + 1, 2, fw, 4);
        break;
      }
      case SVC_TEXT:
        d.textRight(s.label().c_str(), cr, F3);
        break;
      case SVC_STATE: {
        const char* name = s.s == "ok" ? "check" : s.s == "warn" ? "warn" : s.s == "err" ? "cross" : "unknown";
        d.icon(name, cx + (cw - Display::iconWidth(name)) / 2);
        break;
      }
    }
  }
  // Trenner zwischen den Feldern: in der letzten Spalte jedes Feldes (dort ist sonst immer frei)
  if (sepStyle)
    for (int i = 1; i < n; i++) {
      int x = i * sw - 1;
      for (int y = 0; y < 8; y++)
        if (sepStyle == 2 || (y % 2 == 1)) d.pixel(x, y, true);
    }
}

void App::drawConn(Display& d, uint32_t now) {
  // rechts unten blinkt ein Punkt, solange MQTT nicht verbunden ist
  if (!net.mqttOk() && (now / 500) % 2) d.pixel(d.W - 1, 7);
}

// ------------------------------------------------------------ News / Lauftext
bool App::startNews(Zone& z, uint32_t now) {
  String t = rss.nextText();
  if (!t.length()) return false;
  TextItem it{t, 1, false};
  it.news = true;
  startTick(z, it, now);
  return true;
}

void App::startTick(Zone& z, const TextItem& it, uint32_t now) {
  z.tk.it = it;
  z.tk.w = z.d->textWidth(it.s.c_str());
  z.tk.t0 = now;
  z.tk.on = true;
}

void App::drawTick(Zone& z, uint32_t now) {
  Display& d = *z.d;
  Ticker& t = z.tk;
  int W = d.W;
  uint32_t el = now - t.t0;
  if (!z.out.text || z.out.t0 != t.t0 || z.out.blink || !z.out.rep) {   // Funk: Slave laesst den Text selbst laufen
    z.out.text = true;
    z.out.s = t.it.s;
    z.out.w = t.w;
    z.out.t0 = t.t0;
    z.out.blink = false;
    z.out.rep = constrain(t.it.rep, 1, 255);
  }
  d.clear();
  if (t.w <= W) {
    // passt komplett aufs Display: zentriert stehen lassen, 3 s je Wiederholung
    d.text(t.it.s.c_str(), (W - t.w) / 2);
    if (el > 3000UL * t.it.rep) endTick(z);
    return;
  }
  uint32_t steps = el / SCROLL_MS;
  uint32_t span = W + t.w;
  if (steps >= span * t.it.rep) {
    endTick(z);
    return;
  }
  d.text(t.it.s.c_str(), W - (int)(steps % span));
}

void App::endTick(Zone& z) {
  z.tk.on = false;
  z.force = true;
  z.out.text = false;
  z.d->clear();
}

