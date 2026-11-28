// Schedule.cpp
#include "Schedule.h"
#include "config.h"
#include <Preferences.h>

Schedule schedule;

static String hhmm(uint16_t m) {
  char b[8];
  snprintf(b, sizeof b, "%02u:%02u", (unsigned)(m / 60) % 100, (unsigned)(m % 60));
  return b;
}

static bool parseHHMM(const char* s, uint16_t& out) {
  if (!s) return false;
  int h, m;
  if (sscanf(s, "%d:%d", &h, &m) != 2 || h < 0 || h > 24 || m < 0 || m > 59 || (h == 24 && m)) return false;
  out = h * 60 + m;
  return true;
}

void Schedule::reset() {
  day = BRIGHT_DAY;
  prioWake = true;
  rules.clear();
  SchedRule r;                               // bisherige Nachtabsenkung als erste Regel
  r.from = NIGHT_FROM * 60;
  r.to = NIGHT_TO * 60;
  r.b = BRIGHT_NIGHT;
  rules.push_back(r);
}

void Schedule::load() {
  reset();
  Preferences p;
  if (!p.begin("sched", true)) return;
  String s = p.getString("cfg", "");
  p.end();
  if (!s.length()) return;
  JsonDocument d;
  if (deserializeJson(d, s) == DeserializationError::Ok) fromJson(d.as<JsonVariantConst>());
}

void Schedule::save() {
  JsonDocument d;
  toJson(d.to<JsonObject>());
  String s;
  serializeJson(d, s);
  Preferences p;
  p.begin("sched", false);
  p.putString("cfg", s);
  p.end();
}

void Schedule::toJson(JsonObject o) const {
  o["day"] = day;
  o["prio_wake"] = prioWake;
  JsonArray a = o["rules"].to<JsonArray>();
  for (auto& r : rules) {
    JsonObject j = a.add<JsonObject>();
    j["on"] = r.on;
    j["days"] = r.days;
    j["from"] = hhmm(r.from);
    j["to"] = hhmm(r.to);
    j["act"] = r.off ? "off" : "dim";
    j["b"] = r.b;
  }
}

String Schedule::fromJson(JsonVariantConst d) {
  Schedule n = *this;
  if (d["day"].is<int>()) n.day = constrain((int)d["day"], 0, 15);
  if (d["prio_wake"].is<bool>()) n.prioWake = d["prio_wake"];
  if (d["rules"].is<JsonArrayConst>()) {
    n.rules.clear();
    int i = 0;
    for (JsonObjectConst j : d["rules"].as<JsonArrayConst>()) {
      i++;
      SchedRule r;
      r.on = j["on"] | true;
      r.days = (j["days"] | 0x7F) & 0x7F;
      if (!r.days) return "Regel " + String(i) + ": kein Wochentag gewaehlt";
      if (!parseHHMM(j["from"], r.from) || !parseHHMM(j["to"], r.to))
        return "Regel " + String(i) + ": Uhrzeit ungueltig (HH:MM)";
      String act = j["act"] | "dim";
      r.off = act == "off";
      r.b = constrain((int)(j["b"] | 0), 0, 15);
      n.rules.push_back(r);
    }
    if ((int)n.rules.size() > MAX_RULES) return "hoechstens " + String(MAX_RULES) + " Regeln";
  }
  *this = n;
  return "";
}

// tm_wday: 0 = Sonntag -> Bit: Mo=0 ... So=6
static inline int dayBit(int wday) { return 1 << ((wday + 6) % 7); }

bool Schedule::matches(const SchedRule& r, const struct tm& t) {
  if (!r.on) return false;
  int m = t.tm_hour * 60 + t.tm_min;
  int today = dayBit(t.tm_wday);
  int yesterday = dayBit((t.tm_wday + 6) % 7);
  if (r.from == r.to) return r.days & today;                         // ganzer Tag
  if (r.from < r.to) return (r.days & today) && m >= r.from && m < r.to;
  // ueber Mitternacht: Starttag zaehlt (Fr 22:00-06:00 gilt bis Sa 06:00)
  return ((r.days & today) && m >= r.from) || ((r.days & yesterday) && m < r.to);
}

Schedule::Result Schedule::eval(const struct tm& t) const {
  Result res{false, day, -1};
  int offRule = -1;
  for (size_t i = 0; i < rules.size(); i++) {
    if (!matches(rules[i], t)) continue;
    if (rules[i].off) {
      if (offRule < 0) offRule = i;
    } else {
      res.bright = rules[i].b;
      res.rule = i;
    }
  }
  if (offRule >= 0) {
    res.off = true;
    res.rule = offRule;
  }
  return res;
}
