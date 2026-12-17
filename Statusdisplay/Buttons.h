// Buttons.h - externe Taster an frei waehlbaren Pins (bis zu 4)
//
// Je Taster: Pin (D0..D10, 255 = aus), schaltet nach GND (interner Pull-up, Standard) oder nach 3,3 V
// (interner Pull-down), Name, Aktion fuer kurz und lang (ab 0,7 s, loest schon beim Halten aus).
// Ist fuer "lang" keine Aktion gewaehlt, zaehlt auch ein langer Druck als kurz.
// Jeder Druck wird ausserdem gemeldet: MQTT <base>/button/<n> = "short"/"long" (nicht retained) und
// /api/status "buttons" (Zaehler, fuer ioBroker).
// Aktionen: none (nur melden), ack, display, mode, page, bright, timer (arg: Dauer), prio_clear, beep (arg: Ton),
// iob (ioBroker-Datenpunkt setzen, ab 3.35: id = Datenpunkt, arg = Wert, leer/"toggle" = umschalten)
// Flash "btn": p0..p3 (u8, GPIO), cfg (JSON mit dem Rest).
#pragma once
#include <Arduino.h>
#include <functional>
#include <vector>
#include "Json.h"

#define MAX_BUTTONS 4
#define BUTTON_LONG_MS 700

struct ButtonCfg {
  int pin = -1;
  bool high = false;            // true: schaltet nach 3,3 V (Pull-down)
  String name;
  String shortAct = "none", longAct = "none";
  String shortArg, longArg;
  String shortId, longId;       // Aktion "iob": ioBroker-Datenpunkt
};

class Buttons {
public:
  ButtonCfg cfg[MAX_BUTTONS];
  std::function<void(int idx, bool lng)> onPress;
  std::function<const char*(int gpio)> hwUser;   // Pin von der Hardware belegt? (Name oder nullptr)

  void begin();
  void loop(uint32_t now);
  String configure(JsonVariantConst d);          // {"buttons":[{pin,high,name,short,short_arg,long,long_arg},..]}
  void stateJson(JsonObject o, uint32_t now) const;
  void statusJson(JsonArray a, uint32_t now) const;
  const char* userOf(int gpio) const;           // "Taster 2" o. ae., nullptr = frei
  bool any() const;
  uint32_t pressCount() const { uint32_t n = 0; for (auto& s : st) n += s.count; return n; }
  void iobIds(std::vector<String>& out) const;   // Datenpunkte der Aktion "iob" (fuer "umschalten")
  static bool validAction(const String& a);
  static String actionText(const String& a, const String& arg);

private:
  struct St {
    bool raw = false, down = false, longDone = false;
    uint32_t rawT = 0, downT = 0;
    uint32_t count = 0, lastT = 0;
    bool lastLong = false;
  } st[MAX_BUTTONS];
  char names[MAX_BUTTONS][12];
  void load();
  void save();
  void setupPins();
  bool pressed(int i) const;
};

extern Buttons buttons;
const String& buttonAction(const ButtonCfg& c, bool lng, const String** arg, const String** id = nullptr);
