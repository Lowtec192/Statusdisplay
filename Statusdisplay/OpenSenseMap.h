// OpenSenseMap.h - Messwerte einer senseBox von openSenseMap.org holen (z. B. Aussentemperatur)
//
// Im Hintergrund-Task: GET https://api.opensensemap.org/boxes/<boxId> (ohne Konto, ohne Schluessel).
// Jeder Sensor der Box wird zu einem Messwert "osm_<titel>" (z. B. osm_temperatur), der wie die Werte
// vom Feinstaubsensor als Quelle eines Dienstes dient. Weitergegeben wird nur eine NEUE Messung
// (createdAt geaendert) und nur, wenn sie juenger als max_age ist - so veraltet ein Dienst mit
// Zeitlimit ganz normal, wenn die Box nichts mehr sendet.
//
// Konfiguration (Web-UI / POST /api/osm), im Flash unter "osm":
//   {"enabled":true, "box":"<24 Hex-Zeichen oder Link von opensensemap.org>", "interval":5, "max_age":60}
//   {"action":"refresh"} holt sofort.
#pragma once
#include <Arduino.h>
#include <vector>
#include <functional>
#include "Json.h"

struct OsmReading {
  String key;          // osm_temperatur
  String title;        // Temperatur
  String unit;         // °C
  String value;        // "13.02" (leer = Sensor ohne Messung)
  uint32_t created = 0;    // Unix-Zeit der Messung, 0 = unbekannt
  bool old = false;        // aelter als max_age -> nicht weitergegeben
};

class Osm {
public:
  // Messwert an die App: Name, Wert, Bedeutung, Alter der Messung in s
  std::function<void(const String&, const String&, const String&, uint32_t)> onValue;
  std::function<void()> onBoxChange;    // andere Box -> alte osm_-Werte duerfen weg

  void begin();
  void loop(bool allowStart);           // aus loop(): startet Abruf, verteilt Ergebnis
  String configure(JsonVariantConst d); // Fehlertext, leer = ok
  void refresh() { force = true; }
  void stateJson(JsonObject o);
  bool enabled() const { return on && box.length() == 24; }
  bool fetching() const { return busy; }   // Abruf laeuft (TLS belegt viel Speicher)

  // Hilfen (oeffentlich fuer Tests)
  static String boxFromInput(const String& s);       // ID aus Link/Text, "" = keine gefunden
  static String keyFor(const String& title);         // "rel. Luftfeuchte" -> osm_rel_luftfeuchte
  static uint32_t parseIso(const char* s);           // 2026-11-13T09:54:30.123Z -> Unix-Zeit, 0 = Fehler
  String parse(const String& body, std::vector<OsmReading>& out, String& name, String& exposure);  // Fehlertext

private:
  bool on = false;
  String box;
  int interval = 5;           // Minuten
  int maxAge = 60;            // Minuten, 0 = egal
  // Zustand
  String boxName, exposure, error;
  std::vector<OsmReading> readings;
  uint32_t lastFetch = 0;     // millis() des letzten Abrufs
  bool fetched = false;
  bool force = true;
  volatile bool busy = false;
  volatile bool resultReady = false;
  void* mutex = nullptr;
  uint32_t generation = 0;
  // Uebergabe an/vom Task
  String taskBox;
  uint32_t taskGeneration = 0;
  String resBody, resErr;

  void load();
  void save();
  bool due() const;
  void startFetch();
  void apply(const String& body, const String& err);
  static void taskFn(void* arg);
  void taskRun();                // die eigentliche Arbeit (siehe .cpp)
  void lock();
  void unlock();
};

extern Osm osm;
