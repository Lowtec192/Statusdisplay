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

void Beeper::begin(int8_t p, uint8_t volume, uint8_t type) {
  pin = p;
  btype = type <= BUZ_ACTIVE_LOW ? type : BUZ_PASSIVE;
  if (pin < 0) return;
  if (active()) {                               // aktiver Summer: nur schalten
    pinMode(pin, OUTPUT);
    digitalWrite(pin, btype == BUZ_ACTIVE_LOW ? HIGH : LOW);
    return;
  }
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
  if (active()) {
    digitalWrite(pin, btype == BUZ_ACTIVE_LOW ? HIGH : LOW);
  } else {
    ledcWrite(pin, 0);
    ledcDetach(pin);
  }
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
  if (active()) {                               // aktiver Summer: Ton = an, Pause = aus
    bool on = f != 0;
    digitalWrite(pin, (btype == BUZ_ACTIVE_LOW) ? !on : on);
    return;
  }
  if (!f) {
    ledcWrite(pin, 0);
    return;
  }
  ledcChangeFrequency(pin, f, RES);
  ledcWrite(pin, duty);
}

void Beeper::play(uint8_t p) {
  if (pin < 0) return;
  if (p >= 1 && p <= BEEP_ALARM && melody[p].length() && playRtttl(melody[p])) return;
  len = 0;
  if (active()) {                               // aktiv: nur drei Rhythmen (kurz, doppelt, Alarm)
    switch (p) {
      case BEEP_INFO: case BEEP_OK: add(1, 100); break;
      case BEEP_FEHLER: case BEEP_STOERUNG: add(1, 130); add(0, 110); add(1, 130); break;
      case BEEP_ALARM: for (int i = 0; i < 6; i++) { add(1, 200); add(0, 200); } break;
      default: return;
    }
    start();
    return;
  }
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
  start();
}

void Beeper::start() {
  if (!len) return;
  idx = 0;
  tStep = millis();
  tone(seq[0].f);
}

// ---------------------------------------------------------------- RTTTL
// "Name:d=4,o=5,b=120:8c6,8p,4e.,g#,2a5"  Dauer (1,2,4,8,16,32), Note (c..b, h = b, p = Pause), #, Punkt, Oktave
bool Beeper::parse(const String& s, Beeper* out, int* notes, String* err) {
  auto fail = [&](const String& e) { if (err) *err = e; return false; };
  if (!s.length()) return fail("leer");
  if ((int)s.length() > RTTTL_MAX) return fail(String("zu lang (max. ") + RTTTL_MAX + " Zeichen)");
  int c1 = s.indexOf(':'), c2 = c1 < 0 ? -1 : s.indexOf(':', c1 + 1);
  if (c1 < 0 || c2 < 0) return fail("Format: Name:d=4,o=5,b=120:Noten");
  int defD = 4, defO = 6, bpm = 63;
  String hdr = s.substring(c1 + 1, c2);
  hdr.replace(" ", "");
  hdr.toLowerCase();
  int p = 0;
  while (p < (int)hdr.length()) {
    int e = hdr.indexOf(',', p);
    if (e < 0) e = hdr.length();
    String kv = hdr.substring(p, e);
    if (kv.length() > 2 && kv[1] == '=') {
      int v = kv.substring(2).toInt();
      if (kv[0] == 'd' && v > 0) defD = v;
      else if (kv[0] == 'o' && v >= 3 && v <= 8) defO = v;
      else if (kv[0] == 'b' && v >= 10 && v <= 900) bpm = v;
    }
    p = e + 1;
  }
  uint32_t whole = 240000UL / bpm;              // ganze Note in ms
  static const uint8_t SEMI[7] = {9, 11, 0, 2, 4, 5, 7};   // a b c d e f g
  if (out) out->len = 0;
  int n = 0;
  const char* q = s.c_str() + c2 + 1;
  while (*q) {
    while (*q == ' ' || *q == ',') q++;
    if (!*q) break;
    int dur = 0;
    while (isdigit((unsigned char)*q)) dur = dur * 10 + (*q++ - '0');
    if (!dur) dur = defD;
    if (dur != 1 && dur != 2 && dur != 4 && dur != 8 && dur != 16 && dur != 32 && dur != 64)
      return fail(String("Notenlaenge ") + dur + " gibt es nicht (1,2,4,8,16,32)");
    char ch = tolower((unsigned char)*q++);
    int semi = -1;
    if (ch == 'p') semi = -2;
    else if (ch == 'h') semi = 11;
    else if (ch >= 'a' && ch <= 'g') semi = SEMI[ch - 'a'];
    else return fail(String("unbekannte Note '") + ch + "'");
    if (*q == '#') { semi++; q++; }
    bool dot = false;
    if (*q == '.') { dot = true; q++; }
    int oct = defO;
    if (isdigit((unsigned char)*q)) oct = *q++ - '0';
    if (*q == '.') { dot = true; q++; }
    if (*q && *q != ',' && *q != ' ') return fail(String("unerwartetes Zeichen '") + *q + "'");
    uint32_t ms = whole / dur;
    if (dot) ms += ms / 2;
    if (ms > 4000) ms = 4000;
    uint16_t f = 0;
    if (semi != -2) {
      float fr = 440.0f * powf(2.0f, (semi - 9) / 12.0f + (oct - 4));
      f = (uint16_t)constrain((int)lroundf(fr), 40, 12000);
    }
    if (out) {
      if (out->active() && f) {                 // aktiver Summer: Rhythmus, kurze Luecke zwischen den Noten
        uint16_t gap = ms > 60 ? ms / 6 : 10;
        out->add(1, ms - gap);
        out->add(0, gap);
      } else {
        out->add(f, ms);
      }
    }
    n++;
  }
  if (!n) return fail("keine Noten");
  if (notes) *notes = n;
  return true;
}

String Beeper::rtttlCheck(const String& s, int* notes) {
  String err;
  return parse(s, nullptr, notes, &err) ? String("") : err;
}

bool Beeper::playRtttl(const String& s) {
  if (pin < 0) return false;
  if (!parse(s, this, nullptr, nullptr)) { len = 0; return false; }
  start();
  return true;
}

void Beeper::loadMelodies() {
  Preferences p;
  if (!p.begin("beep", true)) return;
  for (int i = 1; i <= BEEP_ALARM; i++) melody[i] = p.getString((String("m") + i).c_str(), "");
  p.end();
}

void Beeper::saveMelodies() {
  Preferences p;
  p.begin("beep", false);
  for (int i = 1; i <= BEEP_ALARM; i++) p.putString((String("m") + i).c_str(), melody[i]);
  p.end();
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
  evPrinter = p.getBool("printer", evPrinter);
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
  p.putBool("printer", evPrinter);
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
  o["printer"] = evPrinter;
  o["repeat"] = repeatMin;
  o["quiet"] = quiet;
  o["slaves"] = slaves;
  o["pending"] = unacked;
  o["present"] = beeper.present();
  o["active"] = beeper.active();                 // aktiver Summer: keine Melodien, nur Rhythmus
  JsonObject m = o["melodies"].to<JsonObject>();
  for (int i = 1; i <= BEEP_ALARM; i++) m[beepName(i)] = beeper.melody[i];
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
  b("printer", evPrinter);
  b("quiet", quiet);
  b("slaves", slaves);
  if (d["melodies"].is<JsonObjectConst>()) {      // {"info":"Name:d=4,o=5,b=120:c,e,g", "alarm":""}
    String nm[BEEP_ALARM + 1];
    for (int i = 1; i <= BEEP_ALARM; i++) nm[i] = beeper.melody[i];
    for (JsonPairConst kv : d["melodies"].as<JsonObjectConst>()) {
      uint8_t p = beepFromName(kv.key().c_str());
      if (!p) return String("unbekanntes Tonmuster: ") + kv.key().c_str();
      String s = kv.value() | "";
      s.trim();
      if (s.length()) {
        String e = Beeper::rtttlCheck(s);
        if (e.length()) return String("Melodie ") + beepName(p) + ": " + e;
      }
      nm[p] = s;
    }
    for (int i = 1; i <= BEEP_ALARM; i++) beeper.melody[i] = nm[i];
    beeper.saveMelodies();
  }
  save();
  return "";
}
