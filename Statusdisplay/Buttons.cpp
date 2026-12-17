// Buttons.cpp - siehe Buttons.h
#include "Buttons.h"
#include "Board.h"
#include "Iob.h"
#include <Preferences.h>

// Welche Aktion gilt? Lang nur, wenn fuer lang eine gewaehlt ist
const String& buttonAction(const ButtonCfg& c, bool lng, const String** arg, const String** id) {
  bool l = lng && c.longAct != "none";
  if (arg) *arg = l ? &c.longArg : &c.shortArg;
  if (id) *id = l ? &c.longId : &c.shortId;
  return l ? c.longAct : c.shortAct;
}

static const char* const ACTIONS[] = {"none", "ack", "display", "mode", "page", "bright", "timer", "prio_clear", "beep", "iob"};
static const uint32_t DEBOUNCE_MS = 25;

bool Buttons::validAction(const String& a) {
  for (const char* x : ACTIONS) if (a == x) return true;
  return false;
}

String Buttons::actionText(const String& a, const String& arg) {
  if (a == "ack") return "quittieren";
  if (a == "display") return "Display an/aus";
  if (a == "mode") return "Modus weiter";
  if (a == "page") return "naechste Seite";
  if (a == "bright") return "Helligkeit weiter";
  if (a == "timer") return "Timer " + arg;
  if (a == "prio_clear") return "Prio-Text weg";
  if (a == "beep") return "Ton " + arg;
  if (a == "iob") return "ioBroker " + (arg.length() ? arg : String("umschalten"));
  return "nur melden";
}

void Buttons::begin() {
  for (int i = 0; i < MAX_BUTTONS; i++) snprintf(names[i], sizeof names[i], "Taster %d", i + 1);
  load();
  setupPins();
}

void Buttons::load() {
  Preferences p;
  if (!p.begin("btn", true)) return;
  for (int i = 0; i < MAX_BUTTONS; i++) {
    int g = p.getUChar(("p" + String(i)).c_str(), 255);
    cfg[i].pin = (g == 255 || !boardPinOk(g)) ? -1 : g;
  }
  String js = p.getString("cfg", "");
  p.end();
  JsonDocument d;
  if (!js.length() || deserializeJson(d, js) != DeserializationError::Ok) return;
  int i = 0;
  for (JsonObjectConst o : d.as<JsonArrayConst>()) {
    if (i >= MAX_BUTTONS) break;
    ButtonCfg& c = cfg[i++];
    c.high = o["high"] | false;
    c.name = o["name"] | "";
    c.shortAct = o["short"] | "none";
    c.longAct = o["long"] | "none";
    c.shortArg = o["short_arg"] | "";
    c.longArg = o["long_arg"] | "";
    c.shortId = o["short_id"] | "";
    c.longId = o["long_id"] | "";
    if (!validAction(c.shortAct)) c.shortAct = "none";
    if (!validAction(c.longAct)) c.longAct = "none";
  }
}

void Buttons::save() {
  Preferences p;
  p.begin("btn", false);
  JsonDocument d;
  JsonArray a = d.to<JsonArray>();
  for (int i = 0; i < MAX_BUTTONS; i++) {
    p.putUChar(("p" + String(i)).c_str(), cfg[i].pin < 0 ? 255 : cfg[i].pin);
    JsonObject o = a.add<JsonObject>();
    const ButtonCfg& c = cfg[i];
    if (c.high) o["high"] = true;
    if (c.name.length()) o["name"] = c.name;
    o["short"] = c.shortAct;
    o["long"] = c.longAct;
    if (c.shortArg.length()) o["short_arg"] = c.shortArg;
    if (c.longArg.length()) o["long_arg"] = c.longArg;
    if (c.shortAct == "iob" && c.shortId.length()) o["short_id"] = c.shortId;
    if (c.longAct == "iob" && c.longId.length()) o["long_id"] = c.longId;
  }
  String js;
  serializeJson(d, js);
  p.putString("cfg", js);
  p.end();
}

void Buttons::setupPins() {
  uint32_t now = millis();
  for (int i = 0; i < MAX_BUTTONS; i++) {
    st[i].down = st[i].longDone = false;
    if (cfg[i].pin < 0) continue;
    pinMode(cfg[i].pin, cfg[i].high ? INPUT_PULLDOWN : INPUT_PULLUP);
    st[i].raw = pressed(i);
    st[i].rawT = now;
    st[i].down = st[i].raw;                // beim Start schon gedrueckt: erst nach dem Loslassen zaehlen
    st[i].longDone = st[i].raw;
  }
}

bool Buttons::pressed(int i) const {
  int v = digitalRead(cfg[i].pin);
  return cfg[i].high ? v == HIGH : v == LOW;
}

bool Buttons::any() const {
  for (auto& c : cfg) if (c.pin >= 0) return true;
  return false;
}

void Buttons::loop(uint32_t now) {
  for (int i = 0; i < MAX_BUTTONS; i++) {
    const ButtonCfg& c = cfg[i];
    if (c.pin < 0) continue;
    St& s = st[i];
    bool r = pressed(i);
    if (r != s.raw) { s.raw = r; s.rawT = now; }
    if (now - s.rawT < DEBOUNCE_MS) continue;          // prellt noch
    bool longUsed = c.longAct != "none";
    if (s.raw && !s.down) {                            // gedrueckt
      s.down = true;
      s.downT = now;
      s.longDone = false;
    } else if (s.raw && s.down && !s.longDone && longUsed && now - s.downT >= BUTTON_LONG_MS) {
      s.longDone = true;                               // lang: schon beim Halten
      s.count++; s.lastT = now; s.lastLong = true;
      Serial.printf("[taster] %d lang\n", i + 1);
      if (onPress) onPress(i, true);
    } else if (!s.raw && s.down) {                     // losgelassen
      s.down = false;
      if (!s.longDone) {
        bool lng = now - s.downT >= BUTTON_LONG_MS;    // ohne Lang-Aktion: als kurz ausfuehren, aber "long" melden
        s.count++; s.lastT = now; s.lastLong = lng;
        Serial.printf("[taster] %d %s\n", i + 1, lng ? "lang" : "kurz");
        if (onPress) onPress(i, lng);
      }
      s.longDone = false;
    }
  }
}

const char* Buttons::userOf(int gpio) const {
  if (gpio < 0) return nullptr;
  for (int i = 0; i < MAX_BUTTONS; i++)
    if (cfg[i].pin == gpio) return names[i];
  return nullptr;
}

String Buttons::configure(JsonVariantConst d) {
  JsonArrayConst a = d["buttons"];
  if (a.isNull()) return "buttons fehlt";
  if (a.size() > MAX_BUTTONS) return "hoechstens " + String(MAX_BUTTONS) + " Taster";
  ButtonCfg n[MAX_BUTTONS];
  int i = 0;
  for (JsonObjectConst o : a) {
    ButtonCfg& c = n[i];
    String who = "Taster " + String(i + 1) + ": ";
    int pin = o["pin"] | -1;
    if (pin == 255) pin = -1;
    if (pin >= 0) {
      if (!boardPinOk(pin)) return who + "GPIO " + String(pin) + " gibt es auf " BOARD_NAME " nicht an der Stiftleiste";
      if (hwUser) {
        const char* u = hwUser(pin);
        if (u) return who + boardPinName(pin) + " ist schon belegt (" + u + ")";
      }
#if defined(ARDUINO_USB_CDC_ON_BOOT) && !ARDUINO_USB_CDC_ON_BOOT
      if (boardUartPin(pin)) return who + boardPinName(pin) + " ist gerade die serielle Schnittstelle";
#endif
      for (int j = 0; j < i; j++)
        if (n[j].pin == pin) return who + boardPinName(pin) + " doppelt";
    }
    c.pin = pin;
    c.high = o["high"] | false;
    c.name = o["name"] | "";
    c.name.trim();
    if (c.name.length() > 20) return who + "Name zu lang (max. 20)";
    c.shortAct = o["short"] | "none";
    c.longAct = o["long"] | "none";
    if (!validAction(c.shortAct) || !validAction(c.longAct)) return who + "unbekannte Aktion";
    c.shortArg = o["short_arg"] | "";
    c.longArg = o["long_arg"] | "";
    c.shortArg.trim();
    c.longArg.trim();
    if (c.shortArg.length() > 20 || c.longArg.length() > 20) return who + "Zusatz zu lang";
    c.shortId = o["short_id"] | "";
    c.longId = o["long_id"] | "";
    c.shortId.trim();
    c.longId.trim();
    if (c.shortAct != "iob") c.shortId = "";
    if (c.longAct != "iob") c.longId = "";
    if ((c.shortAct == "iob" && !Iob::validId(c.shortId)) || (c.longAct == "iob" && !Iob::validId(c.longId)))
      return who + "ioBroker-Datenpunkt fehlt oder ungueltig";
    i++;
  }
  for (int k = 0; k < MAX_BUTTONS; k++) cfg[k] = n[k];
  save();
  setupPins();
  Serial.println("[taster] Einstellungen gespeichert");
  return "";
}

void Buttons::stateJson(JsonObject o, uint32_t now) const {
  o["max"] = MAX_BUTTONS;
  o["long_ms"] = BUTTON_LONG_MS;
  JsonArray a = o["buttons"].to<JsonArray>();
  for (int i = 0; i < MAX_BUTTONS; i++) {
    const ButtonCfg& c = cfg[i];
    JsonObject x = a.add<JsonObject>();
    x["pin"] = c.pin;
    x["high"] = c.high;
    x["name"] = c.name;
    x["short"] = c.shortAct;
    x["short_arg"] = c.shortArg;
    x["long"] = c.longAct;
    x["long_arg"] = c.longArg;
    if (c.shortId.length()) x["short_id"] = c.shortId;
    if (c.longId.length()) x["long_id"] = c.longId;
    x["pressed"] = c.pin >= 0 && st[i].down;
    x["count"] = st[i].count;
    if (st[i].count) {
      x["last"] = st[i].lastLong ? "long" : "short";
      x["ago"] = (now - st[i].lastT) / 1000;
    }
  }
}

void Buttons::iobIds(std::vector<String>& out) const {
  for (auto& c : cfg) {
    if (c.pin < 0) continue;
    if (c.shortAct == "iob" && c.shortId.length()) out.push_back(c.shortId);
    if (c.longAct == "iob" && c.longId.length()) out.push_back(c.longId);
  }
}

void Buttons::statusJson(JsonArray a, uint32_t now) const {
  for (int i = 0; i < MAX_BUTTONS; i++) {
    if (cfg[i].pin < 0) continue;
    JsonObject x = a.add<JsonObject>();
    x["n"] = i + 1;
    x["name"] = cfg[i].name.length() ? cfg[i].name : String(names[i]);
    x["count"] = st[i].count;
    if (st[i].count) {
      x["last"] = st[i].lastLong ? "long" : "short";
      x["ago"] = (now - st[i].lastT) / 1000;
    }
  }
}
