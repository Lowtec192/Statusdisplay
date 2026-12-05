// Waste.cpp - siehe Waste.h
#include "Waste.h"
#include "Net.h"            // timeValid(), localNow()
#include <Preferences.h>
#include <WiFi.h>
#include <time.h>
#include <algorithm>

static const int WASTE_DAYS = 60;          // so weit voraus merken
static const size_t WASTE_MAX = 80;        // Termine
static const size_t ICS_LINE_MAX = 600;        // laengere Zeilen (DESCRIPTION ...) werden abgeschnitten

// ------------------------------------------------------------------ Datum
int32_t IcsReader::dayOf(int y, int m, int d) {    // Howard Hinnant: days_from_civil
  y -= m <= 2;
  const int era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = (unsigned)(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + (int32_t)doe - 719468;
}

void IcsReader::civil(int32_t z, int& y, int& m, int& d) {   // civil_from_days
  z += 719468;
  const int32_t era = (z >= 0 ? z : z - 146096) / 146097;
  const unsigned doe = (unsigned)(z - era * 146097);
  const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const unsigned mp = (5 * doy + 2) / 153;
  d = doy - (153 * mp + 2) / 5 + 1;
  m = mp < 10 ? mp + 3 : mp - 9;
  y = (int)yoe + era * 400 + (m <= 2);
}

int32_t IcsReader::parseDate(const String& v, bool& ok) {
  ok = false;
  if (v.length() < 8) return 0;
  for (int i = 0; i < 8; i++) if (!isdigit((unsigned char)v[i])) return 0;
  int y = v.substring(0, 4).toInt(), m = v.substring(4, 6).toInt(), d = v.substring(6, 8).toInt();
  if (y < 1970 || m < 1 || m > 12 || d < 1 || d > 31) return 0;
  int32_t day = dayOf(y, m, d);
  ok = true;
  // UTC-Zeitpunkt ("...T230000Z"): lokales Datum kann der naechste Tag sein
  if (v.length() >= 16 && v[8] == 'T' && v[15] == 'Z') {
    int hh = v.substring(9, 11).toInt(), mi = v.substring(11, 13).toInt(), ss = v.substring(13, 15).toInt();
    time_t t = (time_t)day * 86400 + hh * 3600 + mi * 60 + ss;
    struct tm tm;
    localtime_r(&t, &tm);
    day = dayOf(tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday);
  }
  return day;
}

// ------------------------------------------------------------------ ICS lesen
void IcsReader::feed(const char* d, int n) {
  for (int i = 0; i < n; i++) {
    char c = d[i];
    if (c == '\r') continue;
    if (c != '\n') {
      if (line.length() < ICS_LINE_MAX) line += c;
      continue;
    }
    // Zeilenende: Fortsetzungszeilen (beginnen mit Leerzeichen/Tab) gehoeren zur vorigen
    if (line.length() && (line[0] == ' ' || line[0] == '\t')) {
      if (pending.length() < ICS_LINE_MAX) pending += line.substring(1);
    } else {
      if (pending.length()) logical(pending);
      pending = line;
    }
    line = "";
  }
}

void IcsReader::finish() {
  if (line.length()) feed("\n", 1);
  if (pending.length()) logical(pending);
  pending = "";
  std::stable_sort(out.begin(), out.end(), [](const Pickup& a, const Pickup& b) { return a.day < b.day; });
}

static String unescape(const String& s) {
  String o;
  for (int i = 0; i < (int)s.length(); i++) {
    if (s[i] == '\\' && i + 1 < (int)s.length()) {
      char n = s[++i];
      o += (n == 'n' || n == 'N') ? ' ' : n;
    } else {
      o += s[i];
    }
  }
  o.trim();
  return o;
}

void IcsReader::logical(const String& l) {
  if (l == "BEGIN:VEVENT") {
    inEvent = true;
    sum = rrule = "";
    start = -1;
    exdates.clear();
    return;
  }
  if (l == "END:VEVENT") {
    if (inEvent) endEvent();
    inEvent = false;
    return;
  }
  if (!inEvent) return;
  int c = l.indexOf(':');
  if (c <= 0) return;
  String name = l.substring(0, c);
  int sc = name.indexOf(';');
  if (sc >= 0) name = name.substring(0, sc);
  name.toUpperCase();
  String val = l.substring(c + 1);
  bool ok;
  if (name == "DTSTART") {
    int32_t d = parseDate(val, ok);
    if (ok) start = d;
  } else if (name == "SUMMARY") {
    sum = unescape(val);
  } else if (name == "RRULE") {
    rrule = val;
  } else if (name == "EXDATE") {
    int p = 0;
    while (p <= (int)val.length()) {
      int q = val.indexOf(',', p);
      if (q < 0) q = val.length();
      int32_t d = parseDate(val.substring(p, q), ok);
      if (ok) exdates.push_back(d);
      p = q + 1;
    }
  }
}

void IcsReader::add(int32_t day) {
  if (day < from || day > until || out.size() >= WASTE_MAX) return;
  for (int32_t x : exdates) if (x == day) return;
  out.push_back({day, sum});
}

static String ruleGet(const String& r, const char* key) {   // "FREQ=WEEKLY;INTERVAL=2" -> Wert
  String k = String(key) + "=";
  String u = ";" + r;
  u.toUpperCase();
  int p = u.indexOf(";" + k);
  if (p < 0) return "";
  p += k.length() + 1;
  int e = u.indexOf(';', p);
  return r.substring(p - 1, e < 0 ? r.length() : e - 1);
}

void IcsReader::endEvent() {
  if (start < 0 || !sum.length()) return;
  events++;
  if (!filter.empty()) {
    String l = sum;
    l.toLowerCase();
    bool hit = false;
    for (auto& f : filter) if (l.indexOf(f) >= 0) hit = true;
    if (!hit) return;
  }
  if (!rrule.length()) {
    add(start);
    return;
  }
  String freq = ruleGet(rrule, "FREQ");
  freq.toUpperCase();
  int iv = max(1, (int)ruleGet(rrule, "INTERVAL").toInt());
  int count = ruleGet(rrule, "COUNT").toInt();
  bool ok;
  int32_t ruleEnd = 0x7fffffff;
  String u = ruleGet(rrule, "UNTIL");
  if (u.length()) {
    int32_t d = parseDate(u, ok);
    if (ok) ruleEnd = d;
  }
  int y, m, d0;
  civil(start, y, m, d0);
  int32_t d = start;
  int n = 0;
  int step = freq == "DAILY" ? iv : freq == "WEEKLY" ? 7 * iv : 0;
  if (step && d < from) {                          // vorspulen statt Jahre durchzuzaehlen
    int32_t k = (from - d) / step;
    d += k * step;
    n += k;
  }
  for (int guard = 0; guard < 3000; guard++) {
    if (count && n >= count) break;
    if (d > ruleEnd || d > until) break;
    add(d);
    n++;
    if (step) {
      d += step;
    } else if (freq == "MONTHLY" || freq == "YEARLY") {
      for (int tries = 0; tries < 48; tries++) {   // 31. -> nur Monate mit 31 Tagen
        if (freq == "MONTHLY") { m += iv; while (m > 12) { m -= 12; y++; } }
        else y += iv;
        int32_t nd = dayOf(y, m, d0);
        int yy, mm, dd;
        civil(nd, yy, mm, dd);
        if (dd == d0) { d = nd; break; }
      }
    } else {
      break;                                       // unbekannte Wiederholung: nur der erste Termin
    }
  }
}

// ------------------------------------------------------------------ Einstellungen
void Waste::begin() { load(); }

void Waste::load() {
  Preferences p;
  if (!p.begin("waste", true)) return;
  on = p.getBool("on", false);
  url = p.getString("url", "");
  remindMin = constrain((int)p.getUShort("rem", 18 * 60), 0, 1439);
  beep = p.getBool("beep", true);
  filter = p.getString("filt", "");
  String a = p.getString("ack", "");
  ackDay = a.length() ? a.toInt() : -1;
  p.end();
}

void Waste::save() {
  Preferences p;
  p.begin("waste", false);
  p.putBool("on", on);
  p.putString("url", url);
  p.putUShort("rem", remindMin);
  p.putBool("beep", beep);
  p.putString("filt", filter);
  p.putString("ack", ackDay >= 0 ? String(ackDay) : String(""));
  p.end();
}

std::vector<String> Waste::filterWords() const {
  std::vector<String> w;
  int p = 0;
  while (p <= (int)filter.length()) {
    int q = filter.indexOf(',', p);
    if (q < 0) q = filter.length();
    String x = filter.substring(p, q);
    x.trim();
    x.toLowerCase();
    if (x.length()) w.push_back(x);
    p = q + 1;
  }
  return w;
}

// ------------------------------------------------------------------ Hilfen
String Waste::whenText(int32_t day, int32_t today) {
  static const char* WT[] = {"So", "Mo", "Di", "Mi", "Do", "Fr", "Sa"};
  int32_t diff = day - today;
  if (diff == 0) return "heute";
  if (diff == 1) return "morgen";
  if (diff > 1 && diff < 7) return WT[((day % 7) + 11) % 7];   // 1.1.1970 war ein Donnerstag
  int y, m, d;
  IcsReader::civil(day, y, m, d);
  return String(d) + "." + String(m) + ".";
}

String Waste::slug(const String& what) {
  String k;
  bool us = true;
  for (int i = 0; i < (int)what.length() && k.length() < 20; i++) {
    unsigned char c = what[i];
    if (c == 0xC3 && i + 1 < (int)what.length()) {
      unsigned char d = what[i + 1];
      const char* rep = (d == 0xA4 || d == 0x84) ? "ae" : (d == 0xB6 || d == 0x96) ? "oe" : (d == 0xBC || d == 0x9C) ? "ue" : (d == 0x9F) ? "ss" : nullptr;
      if (rep) { k += rep; us = false; i++; continue; }
    }
    if (c >= 'A' && c <= 'Z') c = c - 'A' + 'a';
    if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) { k += (char)c; us = false; }
    else if (!us) { k += '_'; us = true; }
  }
  while (k.endsWith("_")) k = k.substring(0, k.length() - 1);
  return k.length() ? k : String("art");
}

static String txtIcon(const String& t) {
  JsonDocument d;
  d["t"] = t;
  d["i"] = "trash";
  String s;
  serializeJson(d, s);
  return s;
}

void Waste::publish(int32_t today) {
  pubDay = today;
  if (!onValue) return;
  if (onDrop) onDrop("muell_");
  if (list.empty()) {
    onValue("muell_naechste", txtIcon("keine"), "Müllabfuhr – nächste Abfuhr");
    return;
  }
  int32_t d = list[0].day;
  String what;
  for (auto& p : list)
    if (p.day == d) what += (what.length() ? "+" : "") + p.what;
  onValue("muell_naechste", txtIcon(what + " " + whenText(d, today)), "Müllabfuhr – nächste Abfuhr (Art + Tag)");
  onValue("muell_tage", String(d - today), "Müllabfuhr – Tage bis zur nächsten Abfuhr");
  std::vector<String> done;
  for (auto& p : list) {
    if (std::find(done.begin(), done.end(), p.what) != done.end() || done.size() >= 10) continue;
    done.push_back(p.what);
    onValue("muell_" + slug(p.what), txtIcon(whenText(p.day, today)), "Müllabfuhr – " + p.what);
  }
}

// ------------------------------------------------------------------ Ablauf
void Waste::tick(int32_t today, int minute) {
  if (!list.empty() && list[0].day < today) {
    list.erase(std::remove_if(list.begin(), list.end(), [&](const Pickup& p) { return p.day < today; }), list.end());
    pubDay = -1;
  }
  if (enabled() && fetched && pubDay != today) publish(today);
  int32_t tomorrow = today + 1;
  String what;
  for (auto& p : list)
    if (p.day == tomorrow) what += (what.length() ? ", " : "") + p.what;
  bool want = enabled() && what.length() && minute >= remindMin && ackDay != tomorrow;
  if (want && remindFor != tomorrow) {
    if (remindText.length() && onRemindEnd) onRemindEnd(remindText);
    remindText = "Morgen: " + what;
    remindFor = tomorrow;
    Serial.printf("[muell] Erinnerung: %s\n", remindText.c_str());
    if (onRemind) onRemind(remindText, beep);
  } else if (!want && remindText.length()) {
    if (onRemindEnd) onRemindEnd(remindText);
    remindText = "";
    remindFor = -1;
  }
}

void Waste::ack() {
  if (remindFor < 0) return;
  ackDay = remindFor;
  save();
  if (onRemindEnd) onRemindEnd(remindText);
  remindText = "";
  remindFor = -1;
  Serial.println("[muell] Erinnerung quittiert");
}

void Waste::loop(uint32_t now, bool allowStart) {
  String err;
  if (bg.poll(err)) {
    IcsReader* r = reader;
    reader = nullptr;
    if (taskGeneration == generation) {
      fetched = true;
      fetchedAt = now;
      if (!err.length() && !r->events) err = "keine Termine im Kalender (ist das ein ICS-Link?)";
      error = err;
      if (!err.length()) {
        list = r->out;
        pubDay = -1;
        tTick = 0;                                   // Quellen/Erinnerung gleich neu berechnen
        Serial.printf("[muell] %d Termine im Kalender, %u in den naechsten %d Tagen\n", r->events, (unsigned)list.size(), WASTE_DAYS);
      } else {
        Serial.printf("[muell] Fehler: %s\n", err.c_str());
      }
    }
    delete r;
  }
  struct tm t;
  bool tv = timeValid() && localNow(t);
  int32_t today = tv ? IcsReader::dayOf(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday) : -1;
  if (tv && (now - tTick >= 10000 || !tTick)) {
    tTick = now;
    tick(today, t.tm_hour * 60 + t.tm_min);
  }
  if (!enabled() || bg.busy() || !allowStart || !tv || WiFi.status() != WL_CONNECTED) return;
  bool need = force || !fetched || (today != fetchedDay && t.tm_hour >= 3) ||
              (error.length() && now - fetchedAt > 30 * 60000UL);
  if (!need || (!force && fetchedAt && now - fetchedAt < 60000UL)) return;
  force = false;
  fetchedAt = now;
  fetchedDay = today;
  taskGeneration = generation;
  reader = new IcsReader();
  reader->from = today;
  reader->until = today + WASTE_DAYS;
  reader->filter = filterWords();
  IcsReader* r = reader;
  String u = url;
  bg.start("muell", [r, u]() {
    String e = httpGetStream(u, [r](const char* d, int n) { r->feed(d, n); return true; }, 30000);
    r->finish();
    return e;
  }, 12288);                                         // TLS braucht ordentlich Stack
}

// ------------------------------------------------------------------ Konfiguration
String Waste::configure(JsonVariantConst d) {
  String act = d["action"] | "";
  if (act == "refresh") {
    if (!enabled()) return "erst einen Kalender-Link eintragen und einschalten";
    force = true;
    return "";
  }
  if (act == "ack") {
    ack();
    return "";
  }
  bool nOn = on, nBeep = beep;
  String nUrl = url, nFilter = filter;
  int nRem = remindMin;
  if (d["url"].is<const char*>()) {
    nUrl = (const char*)d["url"];
    nUrl.trim();
    if (nUrl.length() > 300) return "Link zu lang (max. 300 Zeichen)";
    if (nUrl.length() && !nUrl.startsWith("http://") && !nUrl.startsWith("https://") && !nUrl.startsWith("webcal://"))
      return "Link muss mit https://, http:// oder webcal:// beginnen";
  }
  if (d["remind"].is<const char*>()) {
    int h = -1, m = -1;
    if (sscanf(d["remind"], "%d:%d", &h, &m) != 2 || h < 0 || h > 23 || m < 0 || m > 59) return "Erinnerung: Uhrzeit HH:MM";
    nRem = h * 60 + m;
  }
  if (d["beep"].is<bool>()) nBeep = d["beep"];
  if (d["filter"].is<const char*>()) {
    nFilter = (const char*)d["filter"];
    nFilter.trim();
    if (nFilter.length() > 120) return "Filter zu lang";
  }
  if (d["enabled"].is<bool>()) nOn = d["enabled"];
  if (nOn && !nUrl.length()) return "erst einen Kalender-Link eintragen";
  bool reload = nUrl != url || nFilter != filter || (nOn && !on);
  on = nOn; url = nUrl; remindMin = nRem; beep = nBeep; filter = nFilter;
  save();
  if (reload) {
    generation++;
    list.clear();
    fetched = false;
    error = "";
    if (onDrop) onDrop("muell_");
    force = true;
  }
  if (!on && remindText.length()) {
    if (onRemindEnd) onRemindEnd(remindText);
    remindText = "";
    remindFor = -1;
  }
  tTick = 0;                                       // Erinnerung gleich neu pruefen
  Serial.printf("[muell] %s, Erinnerung ab %02d:%02d\n", on ? "an" : "aus", remindMin / 60, remindMin % 60);
  return "";
}

void Waste::stateJson(JsonObject o, uint32_t now) const {
  o["enabled"] = on;
  o["url"] = url;
  char b[8];
  snprintf(b, sizeof b, "%02d:%02d", remindMin / 60, remindMin % 60);
  o["remind"] = b;
  o["beep"] = beep;
  o["filter"] = filter;
  o["busy"] = bg.busy();
  if (error.length()) o["error"] = error;
  if (fetched) o["fetched_ago"] = (now - fetchedAt) / 1000;
  if (remindText.length()) o["reminder"] = remindText;
  struct tm t;
  int32_t today = timeValid() && localNow(t) ? IcsReader::dayOf(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday) : -1;
  JsonArray a = o["next"].to<JsonArray>();
  for (size_t i = 0; i < list.size() && i < 12; i++) {
    JsonObject x = a.add<JsonObject>();
    int y, m, d;
    IcsReader::civil(list[i].day, y, m, d);
    char ds[12];
    snprintf(ds, sizeof ds, "%04d-%02d-%02d", y, m, d);
    x["date"] = ds;
    if (today >= 0) x["when"] = whenText(list[i].day, today);
    x["what"] = list[i].what;
  }
}

void Waste::statusJson(JsonObject o) const {
  o["reminder"] = remindText;
  if (list.empty()) return;
  struct tm t;
  int32_t today = timeValid() && localNow(t) ? IcsReader::dayOf(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday) : -1;
  int32_t d = list[0].day;
  String what;
  for (auto& p : list)
    if (p.day == d) what += (what.length() ? ", " : "") + p.what;
  int y, m, dd;
  IcsReader::civil(d, y, m, dd);
  char ds[12];
  snprintf(ds, sizeof ds, "%04d-%02d-%02d", y, m, dd);
  o["next"] = what;
  o["next_date"] = ds;
  if (today >= 0) {
    o["days"] = d - today;
    o["when"] = whenText(d, today);
  }
}
