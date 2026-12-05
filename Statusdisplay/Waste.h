// Waste.h - Muellabfuhr aus einem Kalender-Link (ICS/iCal), ab Werk aus
//
// Die meisten Entsorger bieten ihren Abfuhrkalender als ICS-Link an (oft "webcal://..." oder "Kalender
// abonnieren"). Der wird einmal am Tag (und nach dem Start/Aendern) geladen und zeilenweise gelesen,
// gemerkt werden nur die Termine der naechsten 60 Tage. Wiederholungen (RRULE: taeglich/woechentlich/
// monatlich mit INTERVAL, COUNT, UNTIL) und EXDATE werden verstanden.
//
// Ergebnis:
//   - Messwerte (Quellen fuer Dienste): muell_naechste {"t":"Gelb morgen","i":"trash"}, muell_tage (Zahl),
//     je Art muell_<art> {"t":"Di","i":"trash"} ("heute" / "morgen" / Wochentag / Datum)
//   - Erinnerung am Vorabend ab <remind> Uhr: Prio-Text "Morgen: Gelbe Tonne" + Ton (einmal).
//     Endet mit Quittieren (Web, REST, MQTT, BOOT-Taste) oder um Mitternacht.
// Konfiguration (POST /api/waste), im Flash unter "waste":
//   {"enabled":true,"url":"https://..","remind":"18:00","beep":true,"filter":"Gelb, Bio"} | {"action":"refresh"|"ack"}
#pragma once
#include <Arduino.h>
#include <vector>
#include <functional>
#include "Json.h"
#include "Fetch.h"

struct Pickup {
  int32_t day;        // Tage seit 1.1.1970 (lokales Datum)
  String what;        // SUMMARY, z. B. "Gelbe Tonne"
};

// Zeilenweiser ICS-Leser: feed() mit beliebigen Stuecken, finish() am Ende
class IcsReader {
public:
  int32_t from = 0, until = 0;      // nur Termine in [from, until] (Tage)
  std::vector<String> filter;       // Teilwoerter (klein), leer = alle
  std::vector<Pickup> out;
  int events = 0;                   // gelesene VEVENTs
  void feed(const char* d, int n);
  void finish();
  static int32_t dayOf(int y, int m, int d);
  static void civil(int32_t day, int& y, int& m, int& d);
  static int32_t parseDate(const String& v, bool& ok);   // "20261208", "20261208T060000", "...Z" -> lokales Datum

private:
  String line, pending;             // pending = logische Zeile (Fortsetzungszeilen angehaengt)
  bool inEvent = false;
  String sum, rrule;
  int32_t start = -1;
  std::vector<int32_t> exdates;
  void logical(const String& l);
  void endEvent();
  void add(int32_t day);
};

class Waste {
public:
  bool on = false;
  String url;
  int remindMin = 18 * 60;          // Vorabend ab (Minuten nach Mitternacht)
  bool beep = true;
  String filter;                    // Komma-Liste, leer = alle Arten

  std::function<void(const String& key, const String& val, const String& label)> onValue;
  std::function<void(const String& prefix)> onDrop;
  std::function<void(const String& text, bool beep)> onRemind;     // Prio-Text setzen (+ Ton)
  std::function<void(const String& text)> onRemindEnd;             // Prio-Text weg, falls noch unserer

  void begin();
  void loop(uint32_t now, bool allowStart);
  String configure(JsonVariantConst d);
  void ack();                       // Erinnerung fuer diese Abfuhr beenden
  bool reminding() const { return remindText.length() > 0; }
  void stateJson(JsonObject o, uint32_t now) const;
  void statusJson(JsonObject o) const;
  bool fetching() const { return bg.busy(); }
  bool enabled() const { return on && url.length() > 0; }

  // Hilfen (oeffentlich fuer Tests)
  static String whenText(int32_t day, int32_t today);   // "heute" / "morgen" / "Di" / "15.12."
  static String slug(const String& what);
  void tick(int32_t today, int minuteOfDay);           // Erinnerung/Quellen fuer "jetzt" (Tests rufen direkt)
  std::vector<Pickup> list;         // ab heute, sortiert

private:
  String error;
  uint32_t fetchedAt = 0;
  int32_t fetchedDay = -1;
  bool fetched = false, force = true;
  BgFetch bg;
  IcsReader* reader = nullptr;      // gehoert waehrend des Abrufs dem Task
  uint32_t generation = 0, taskGeneration = 0;
  int32_t ackDay = -1;              // fuer diesen Abfuhrtag quittiert
  int32_t pubDay = -1;              // Quellen zuletzt fuer diesen Tag berechnet
  String remindText;
  int32_t remindFor = -1;
  uint32_t tTick = 0;
  void load();
  void save();
  void publish(int32_t today);
  std::vector<String> filterWords() const;
};

extern Waste waste;
