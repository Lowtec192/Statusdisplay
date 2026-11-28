// Beeper.cpp
#include "Beeper.h"
#include <Preferences.h>

Beeper beeper;
Alerts alerts;

static const char* NAMES[] = {"", "info", "ok", "fehler", "stoerung", "alarm"};
const char* beepName(uint8_t p) { return p <= BEEP_ALARM ? NAMES[p] : ""; }
uint8_t beepFromName(const String& s) {
  String n = s;
  n.trim();
  n.toLowerCase();
  if (n == "test") return BEEP_FEHLER;
  if (n == "störung") return BEEP_STOERUNG;
  for (uint8_t i = 1; i <= BEEP_ALARM; i++) if (n == NAMES[i]) return i;
  return 0;
}

// ---------------------------------------------------------------- Summer
static const uint8_t RES = 10;                  // 10 Bit PWM

void Beeper::begin(int8_t p, uint8_t volume) {
  pin = p;
  if (pin < 0) return;
  // Lautstaerke ueber das Tastverhaeltnis: 50 % = laut, kleiner = leiser
  setVolume(volume);
  if (!ledcAttach(pin, 2000, RES)) {
    Serial.printf("[beep] GPIO %d geht nicht\n", pin);
    pin = -1;
    return;
  }
  ledcWrite(pin, 0);
}

void Beeper::end() {
  if (pin < 0) return;
  ledcWrite(pin, 0);
  ledcDetach(pin);
  pinMode(pin, INPUT);
  pin = -1;
  len = idx = 0;
}

void Beeper::setVolume(uint8_t volume) {
  // Lautstaerke ueber das Tastverhaeltnis: 50 % = laut, kleiner = leiser
  static const uint32_t DUTY[] = {0, 40, 150, 512};
  duty = DUTY[constrain((int)volume, 1, 3)];
}

void Beeper::tone(uint16_t f) {
  if (pin < 0) return;
  if (!f) {
    ledcWrite(pin, 0);
    return;
  }
  ledcChangeFrequency(pin, f, RES);
  ledcWrite(pin, duty);
}

void Beeper::play(uint8_t p) {
  if (pin < 0) return;
  len = 0;
  auto add = [&](uint16_t f, uint16_t ms) { if (len < 16) seq[len++] = {f, ms}; };
  switch (p) {
    case BEEP_INFO: add(2400, 70); break;
    case BEEP_OK: add(1800, 70); add(0, 40); add(2400, 110); break;
    case BEEP_FEHLER: add(2700, 150); add(0, 90); add(2700, 150); break;
    case BEEP_STOERUNG: add(2200, 260); add(0, 80); add(1500, 380); break;
    case BEEP_ALARM:
      for (int i = 0; i < 5; i++) { add(3000, 160); add(2000, 160); }
      break;
    default: return;
  }
  idx = 0;
  tStep = millis();
  tone(seq[0].f);
}

void Beeper::stop() {
  len = idx = 0;
  tone(0);
}

void Beeper::loop(uint32_t now) {
  if (idx >= len) return;
  if ((int32_t)(now - tStep) < (int32_t)seq[idx].ms) return;   // tStep kann frischer sein als now
  tStep = now;
  if (++idx >= len) { tone(0); return; }
  tone(seq[idx].f);
}

// ---------------------------------------------------------------- Stoerungen
void Alerts::load() {
  Preferences p;
  if (!p.begin("beep", true)) return;
  on = p.getBool("on", on);
  evSvcErr = p.getBool("err", evSvcErr);
  evStale = p.getBool("stale", evStale);
  evSmell = p.getBool("smell", evSmell);
  evSlave = p.getBool("slave", evSlave);
  evMqtt = p.getBool("mqtt", evMqtt);
  evPrio = p.getBool("prio", evPrio);
  repeatMin = p.getUChar("rep", repeatMin);
  quiet = p.getBool("quiet", quiet);
  slaves = p.getBool("slaves", slaves);
  p.end();
}

void Alerts::save() {
  Preferences p;
  p.begin("beep", false);
  p.putBool("on", on);
  p.putBool("err", evSvcErr);
  p.putBool("stale", evStale);
  p.putBool("smell", evSmell);
  p.putBool("slave", evSlave);
  p.putBool("mqtt", evMqtt);
  p.putBool("prio", evPrio);
  p.putUChar("rep", repeatMin);
  p.putBool("quiet", quiet);
  p.putBool("slaves", slaves);
  p.end();
}

uint8_t Alerts::worst() const {
  uint8_t w = 0;
  for (auto& f : faults) if (f.level > w) w = f.level;
  return w;
}

void Alerts::beep(uint8_t p, uint32_t now, bool force) {
  if (!on || !sound) return;
  bool dark = displayOn && !displayOn();
  if (quiet && dark && p != BEEP_ALARM && !force) return;   // nachts nur der Geruchsalarm
  sound(p);
  tLastBeep = now;
}

void Alerts::loop(uint32_t now) {
  if (now - tCheck < 1000) return;
  tCheck = now;
  std::vector<Fault> cur;
  if (collect) collect(cur, now);
  // neue Stoerungen?
  bool added = false, changed = cur.size() != faults.size();
  uint8_t newLevel = 0;
  std::vector<uint32_t> ns;
  for (auto& f : cur) {
    int old = -1;
    for (size_t i = 0; i < faults.size(); i++) if (faults[i].key == f.key) old = i;
    ns.push_back(old >= 0 ? since[old] : now);
    if (old < 0) {
      added = changed = true;
      if (f.level > newLevel) newLevel = f.level;
    } else if (faults[old].text != f.text) {
      changed = true;
    }
  }
  faults = cur;
  since = ns;
  if (faults.empty()) unacked = false;
  if (added) {
    unacked = true;
    beep(newLevel, now, false);
  } else if (unacked && !faults.empty()) {
    // offene Stoerung wiederholen: Geruch alle 30 s, sonst nach Einstellung
    uint32_t every = worst() == BEEP_ALARM ? 30000UL : repeatMin * 60000UL;
    if (every && now - tLastBeep >= every) beep(worst(), now, false);
  }
  if (changed && onChange) {
    JsonDocument doc;
    JsonArray a = doc.to<JsonArray>();
    for (auto& f : faults) a.add(f.text);
    String s;
    serializeJson(doc, s);
    onChange(s);
  }
}

void Alerts::ack() {
  if (unacked) Serial.println("[beep] quittiert");
  unacked = false;
}

void Alerts::prioStarted() {
  if (evPrio) beep(BEEP_INFO, millis(), false);
}

void Alerts::json(JsonObject o, uint32_t now) const {
  o["on"] = on;
  o["svc_err"] = evSvcErr;
  o["stale"] = evStale;
  o["smell"] = evSmell;
  o["slave"] = evSlave;
  o["mqtt"] = evMqtt;
  o["prio"] = evPrio;
  o["repeat"] = repeatMin;
  o["quiet"] = quiet;
  o["slaves"] = slaves;
  o["pending"] = unacked;
  o["present"] = beeper.present();
  JsonArray a = o["faults"].to<JsonArray>();
  for (size_t i = 0; i < faults.size(); i++) {
    JsonObject x = a.add<JsonObject>();
    x["key"] = faults[i].key;
    x["text"] = faults[i].text;
    x["alarm"] = faults[i].level == BEEP_ALARM;
    x["age"] = (now - since[i]) / 1000;
  }
}

String Alerts::fromJson(JsonVariantConst d) {
  auto b = [&](const char* k, bool& v) { if (!d[k].isNull()) v = d[k].as<bool>(); };
  if (!d["repeat"].isNull()) {
    int r = d["repeat"].as<int>();
    if (r < 0 || r > 240) return "Wiederholen: 0..240 min";
    repeatMin = r;
  }
  b("on", on);
  b("svc_err", evSvcErr);
  b("stale", evStale);
  b("smell", evSmell);
  b("slave", evSlave);
  b("mqtt", evMqtt);
  b("prio", evPrio);
  b("quiet", quiet);
  b("slaves", slaves);
  save();
  return "";
}
