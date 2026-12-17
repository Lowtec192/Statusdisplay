// Screens.cpp - App: Kern (Dienst-Zustand, Start, Eingang MQTT/REST, Lauf- und Prio-Text, Ablauf, Zeitplan, Zustand)
// Die App ist auf mehrere Dateien verteilt:
//   Screens.cpp     Kern (diese Datei)
//   AppServices.cpp Dienste, Seiten, Empfangsliste, Merken, Sensorwerte
//   AppZones.cpp    Zonen im Verbund, eigener Prio-Text je Display, Szenen, Inhalt je Zone, Senden an Slaves
//   AppDraw.cpp     Zeichnen: Uhr, Uebersicht, News und Lauftext
#include "Screens.h"
#include "Beeper.h"
#include "Matrix.h"
#include "Display.h"
#include "Net.h"
#include "Rss.h"
#include "Json.h"
#include <Preferences.h>
#include "Schedule.h"
#include <time.h>
#include <algorithm>


// ============================================================ Dienst
void ServiceState::update(const String& payload) {
  String p = payload;
  p.trim();
  hasV = false;
  t = "";
  s = "";
  icon = "";
  if (p.startsWith("{")) {
    JsonDocument doc;
    if (deserializeJson(doc, p) == DeserializationError::Ok) {
      if (doc["v"].is<float>()) { v = doc["v"]; hasV = true; }
      if (doc["t"].is<const char*>()) t = (const char*)doc["t"];
      else if (!doc["t"].isNull()) t = doc["t"].as<String>();
      if (doc["s"].is<const char*>()) { s = (const char*)doc["s"]; s.toLowerCase(); }
      if (doc["i"].is<const char*>()) icon = (const char*)doc["i"];   // Icon wechselt mit dem Wert (Wetter, Muell)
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
  if (hasV && cfg.type == SVC_GRAPH) { acc += v; accN++; }
}

// Verlauf: alle span/GRAPH_POINTS einen Punkt (Mittel der Werte seitdem, sonst der letzte noch frische Wert)
void ServiceState::graphTick(uint32_t now) {
  if (cfg.type != SVC_GRAPH) { if (!hist.empty()) std::vector<float>().swap(hist); return; }
  uint32_t iv = (uint32_t)cfg.span * 60000UL / GRAPH_POINTS;
  if (hist.size() != GRAPH_POINTS) { hist.assign(GRAPH_POINTS, NAN); histT = now; }
  int guard = 0;
  while (now - histT >= iv && guard++ < GRAPH_POINTS) {
    histT += iv;
    float p = accN ? acc / accN : (hasV && !stale(now) ? v : NAN);
    acc = 0;
    accN = 0;
    hist.erase(hist.begin());
    hist.push_back(p);
  }
  if (now - histT >= iv) histT = now;                 // lange nicht gelaufen: neu ansetzen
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
  uint16_t sp = p.getUShort("speed", SCROLL_MS);
  uint16_t psp = p.getUShort("prioSpeed", 0);
  p.end();
  scrollMs = speedOk(sp) ? sp : SCROLL_MS;
  loadScenes();
  if (pt.length()) setPrio(pt, pb, psp);
  if (zp.length()) {                               // eigene Prio-Texte je Display
    JsonDocument d;
    if (deserializeJson(d, zp) == DeserializationError::Ok) {
      for (JsonPair kv : d.as<JsonObject>()) {
        OwnPrio o;
        o.t = kv.value()["t"] | "";
        o.blink = kv.value()["b"] | false;
        o.speed = kv.value()["sp"] | 0;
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

void App::onMessage(const String& sub, const String& payload) {
  if (sub.startsWith("svc/")) {
    svcInput(sub.substring(4), payload, "MQTT");
  } else if (sub == "text") {
    addText(payload);
  } else if (sub == "cmd/scroll_ms") {            // Lauftext-Tempo fuer alle: ms pro Pixel
    String err = setScrollMs(payload.toInt());
    if (err.length()) Serial.printf("[app] %s\n", err.c_str());
  } else if (sub == "cmd/matrix") {              // Regen: "start", "stop", Zahl = Dauer in s, JSON wie /api/matrix
    String p = payload;
    p.trim();
    JsonDocument d;
    if (p.startsWith("{")) deserializeJson(d, p);
    else if (p == "stop") d["action"] = "stop";
    else { d["action"] = "start"; if (p.length() && p != "start") d["dur"] = p.toInt(); }
    if (!d["action"].is<const char*>() && !d["action"].isNull()) d["action"] = "";
    String err = mx.configure(d.as<JsonVariantConst>());
    if (err.length()) Serial.printf("[matrix] %s\n", err.c_str());
  } else if (sub == "cmd/timer") {               // Kurzzeit-Timer: "10" = 10 min, "90s", "1:30", "stop", "ack", JSON
    String err = timerCommand(payload);
    if (err.length()) Serial.printf("[timer] %s\n", err.c_str());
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
      if (onAck) onAck();
    } else if (uint8_t b = beepFromName(p)) {
      if (alerts.sound) alerts.sound(b);
    } else if (p.indexOf(':') > 0 && !Beeper::rtttlCheck(p).length()) {   // RTTTL-Melodie
      beeper.playRtttl(p);
      if (alerts.slaves && link) link->beepSlaves(BEEP_INFO, p);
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
    int sp = doc["speed"] | 0;                     // ms pro Pixel, sonst Einstellung
    it.speed = speedOk(sp) ? sp : 0;
    String zone = doc["zone"].isNull() ? String("") : doc["zone"].as<String>();
    if (it.prio && zone.length()) {    // eigener Prio-Text fuer ein Display
      String err = setZonePrio(zone, it.s, blink, it.speed);
      if (err.length()) Serial.printf("[app] Prio-Text abgelehnt: %s\n", err.c_str());
      return;
    }
  }
  if (it.prio) {                       // Prio: dauerhaft; leerer Text beendet ihn
    setPrio(it.s, blink, it.speed);
    return;
  }
  if (!it.s.length() || !textOn) return;
  it.rep = max(1, it.rep);
  if ((int)queue.size() < TEXT_QUEUE) queue.push_back(it);
}

String App::setScrollMs(int ms) {
  if (!speedOk(ms)) return String("Tempo: ") + SCROLL_MIN + ".." + SCROLL_MAX + " ms pro Pixel";
  scrollMs = ms;
  saveFlags();
  forceAll();
  return "";
}

void App::setPrio(const String& text, bool blink, uint16_t speed) {
  String t = text;
  t.trim();
  if (t.length() > 300) t = t.substring(0, 300);
  if (t.length() && t != prioText && onPrio) onPrio();
  prioText = t;
  prioBlink = blink && t.length();
  prioSpeed = t.length() && speedOk(speed) ? speed : 0;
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
  p.putUShort("prioSpeed", prioSpeed);
  p.putUShort("speed", scrollMs);
  p.end();
}

void App::update() {
  uint32_t now = millis();
  if (link && link->rev != zonesRev) syncZones();
  timerLoop(now);
  mxRackSync();
  for (auto& st : svc) st.graphTick(now);    // Verlauf-Dienste sammeln auch bei dunklem Display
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
  curBright = b;                                   // Grundstufe (geht auch an die Slaves)
  // beat im Regen: Helligkeit pulsiert (nur das eigene Display; Slaves pulsieren selbst)
  uint32_t nowMs = millis();
  int bb = mxOnZone(0, nowMs) ? min(15, b + mx.boost(nowMs)) : b;
  if (bb != curSetB) {
    curSetB = bb;
    disp0.brightness(bb);
  }
}

void App::stateJson(JsonObject o) {
  uint32_t now = millis();
  o["mode"] = mode;
  const Zone& z0 = zones[0];
  if (timerActive()) timerJson(o["timer"].to<JsonObject>(), now);
  o["screen"] = mxOnZone(0, now) ? String("matrix")
              : timerActive() && zoneIn(prioZones, 0) ? String("timer")
              : zonePrioActive(0) ? String("prio")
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
  o["scroll_ms"] = scrollMs;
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
    s["icon"] = svc[i].iconName();               // ggf. aus dem Wert (Wetter)
    s["type"] = typeName(svc[i].cfg.type);
    if (svc[i].cfg.src.length()) s["src"] = svc[i].cfg.src;
    if (svc[i].cfg.iob.length()) s["iob"] = svc[i].cfg.iob;
    s["page"] = svc[i].cfg.page;
    s["label"] = svc[i].label();
    if (svc[i].hasV) s["v"] = svc[i].v;
    s["s"] = svc[i].s;
    s["stale"] = svc[i].stale(now);
    if (svc[i].everSeen) s["age"] = (now - svc[i].seen) / 1000;
    if (svc[i].cfg.type == SVC_GRAPH && svc[i].hist.size() == GRAPH_POINTS) {   // Verlauf fuer die Web-UI
      s["span"] = svc[i].cfg.span;
      JsonArray h = s["hist"].to<JsonArray>();
      for (float f : svc[i].hist) {
        if (f == f) h.add(roundf(f * 100) / 100);
        else h.add(nullptr);
      }
    }
  }
}
