// Schedule.h - Zeitplan fuer Helligkeit und Abschalten (Web-UI -> Flash)
//
// Regeln: Wochentage, von-bis (auch ueber Mitternacht), Aktion "Helligkeit X" oder "aus".
// Ueberschneiden sich Regeln, gewinnt "aus", sonst die unterste passende Regel.
// Greift keine Regel, gilt die Grundhelligkeit.
// JSON (MQTT cmd/schedule, POST /api/schedule):
//   {"day":4,"prio_wake":true,"rules":[{"on":true,"days":127,"from":"22:00","to":"06:00","act":"dim","b":0}]}
//   days: Bitmaske Mo=1 Di=2 Mi=4 Do=8 Fr=16 Sa=32 So=64;  act: "dim" oder "off"
#pragma once
#include <Arduino.h>
#include "Json.h"
#include <vector>
#include <time.h>

static const int MAX_RULES = 8;

struct SchedRule {
  bool on = true;
  uint8_t days = 0x7F;       // alle Tage
  uint16_t from = 0;         // Minuten seit Mitternacht
  uint16_t to = 0;
  bool off = false;          // true = Display aus, false = Helligkeit b
  uint8_t b = 0;
};

struct Schedule {
  uint8_t day = 4;           // Grundhelligkeit
  bool prioWake = true;      // Prio-Text schaltet das Display trotzdem ein
  std::vector<SchedRule> rules;

  struct Result {
    bool off;
    int bright;
    int rule;                // Index der bestimmenden Regel, -1 = Grundhelligkeit
  };

  void load();
  void save();
  void reset();                              // Werkseinstellung aus config.h
  void toJson(JsonObject o) const;
  String fromJson(JsonVariantConst d);       // Fehlertext, leer = ok
  Result eval(const struct tm& t) const;
  static bool matches(const SchedRule& r, const struct tm& t);
};

extern Schedule schedule;
