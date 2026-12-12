// AppZones.cpp - App: Zonen im Verbund, eigener Prio-Text je Display, Szenen, Inhalt je Zone, Senden an Slaves
// Teil der Klasse App (Screens.h); Aufteilung siehe Kopf von Screens.cpp
#include "Screens.h"
#include "Display.h"
#include "Matrix.h"
#include "Beeper.h"
#include "Net.h"
#include "Rss.h"
#include "Json.h"
#include <Preferences.h>
#include "Schedule.h"
#include <time.h>
#include <algorithm>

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
  return ((prioActive() || timerActive()) && zoneIn(prioZones, i)) || ownPrio.count(zones[i].id) > 0 || mxOnZone(i, millis());
}

// Regnet es gerade auf Zone i? Darueber liegen Geruchsalarm, Kurzzeit-Timer (Prio-Displays) und offene Stoerungen
bool App::mxOnZone(size_t i, uint32_t now) const {
  if (!mx.visible(now) || alerts.pending()) return false;
  if ((alarmText.length() || timerActive()) && zoneIn(prioZones, i)) return false;
  return i == 0 || i < zones.size();
}

// Lage im Rack: Master oben (Zone 0), Slaves in ihrer Reihenfolge darunter, W = breitestes Display
void App::mxRackSync() {
  MxRack k;
  k.idx = 0;
  k.n = zones.size();
  k.gap = mx.gap;
  k.w = zones[0].d->W;
  k.W = 0;
  for (auto& z : zones) if (z.d->W > k.W) k.W = z.d->W;
  mx.rack = k;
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

String App::setZonePrio(const String& zone, const String& text, bool blink, uint16_t speed) {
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
    o.speed = speedOk(speed) ? speed : 0;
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
    if (kv.second.speed) o["sp"] = kv.second.speed;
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

void App::drawLoop(Zone& z, const String& s, int w, uint32_t t0, uint32_t now, bool blink, uint16_t speed) {
  uint16_t sp = speedOf(speed);
  z.d->loopText(s.c_str(), w, now - t0, blink, sp);
  if (!z.out.text || z.out.t0 != t0 || z.out.blink != blink || z.out.rep || z.out.speed != sp || z.out.s != s) {
    z.out.speed = sp;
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
  // digitaler Regen: ueber allem ausser Alarm/Timer/Stoerung (mxOnZone); Slaves zeichnen ihn selbst
  if (mxOnZone(i, now)) {
    z.out.text = false;
    z.force = true;                                // danach sofort normal neu zeichnen
    d.clear();
    if (i == 0) mxDraw(d, mx.run, mx.rack, now);
    return;
  }
  // Kurzzeit-Timer: vom Benutzer gestartet und kurz -> vor den Prio-Texten
  if (timerActive() && zoneIn(prioZones, i)) {
    if (!z.force && (int32_t)(now - z.redrawT) < 0) return;
    z.force = false;
    z.redrawT = now + 200;
    z.out.text = false;
    d.clear();
    drawTimer(d, now);
    return;
  }
  auto op = ownPrio.find(z.id);
  if (op != ownPrio.end()) {
    drawLoop(z, op->second.t, op->second.w, op->second.t0, now, op->second.blink, op->second.speed);
    return;
  }
  if (prioText.length() && zoneIn(prioZones, i)) {
    drawLoop(z, prioText, prioW, prioT0, now, prioBlink, prioSpeed);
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
    if (link && i - 1 < link->slaves.size() && link->slaves[i - 1].serial == z.id) {
      uint8_t b = curBright < 0 ? 0 : curBright;
      bool rain = mxOnZone(i, now);
      link->pushMatrix(i - 1, rain, zoneOn(i), b, now);   // Regen: Slave zeichnet selbst
      if (!rain) link->push(i - 1, *z.d, z.out, b, zoneOn(i), now);
    }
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
