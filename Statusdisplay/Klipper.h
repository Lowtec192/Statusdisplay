// Klipper.h - Status von 3D-Druckern mit Klipper/Moonraker (bis zu 3 Drucker)
//
// Im Hintergrund-Task je Drucker: GET http://<adresse>/printer/objects/query?print_stats&virtual_sdcard&
//   display_status&extruder&heater_bed   (Moonraker, Standard-Port 7125; optional "X-Api-Key").
// Daraus werden Messwerte, die wie openSenseMap als Quelle eines Dienstes dienen:
//   kl_<name>         Fortschritt mit Zustand: {"v":42,"t":"42% 1:20","s":"ok"} (pausiert = warn, Fehler = err)
//   kl_<name>_duese / _bett   Temperatur in °C
//   kl_<name>_rest    Restzeit in Minuten (nur waehrend des Drucks)
// Ereignisse: Druck fertig -> Lauftext + Ton "ok"; Fehler/pausiert -> Stoerung (Beeper, bis quittiert).
// Abfrage alle 10 s waehrend des Drucks, sonst alle 30 s, nicht erreichbar alle 60 s.
#pragma once
#include <Arduino.h>
#include <functional>
#include <vector>
#include "Json.h"

struct Fault;

struct KlipperPrinter {
  // Einstellungen
  String name;                 // Anzeige-Name, daraus der Schluessel kl_<name>
  String host;                 // IP oder Name, optional :Port (Standard 7125)
  String key;                  // API-Key, leer = ohne Anmeldung
  bool on = true;
  // Zustand (aus der letzten Abfrage)
  String state;                // standby / printing / paused / complete / cancelled / error ("" = unbekannt)
  String file, message;
  float progress = 0;          // 0..1
  float printDur = 0;          // s reine Druckzeit
  float nozzle = NAN, nozzleT = NAN, bed = NAN, bedT = NAN;
  int layer = -1, layers = -1;
  bool reachable = false;
  String error;                // letzter Abruffehler
  uint32_t fetchedAt = 0, nextAt = 0;
  bool ever = false;
};

class Klipper {
public:
  static const int MAX = 3;
  std::vector<KlipperPrinter> printers;

  void begin();
  void loop(uint32_t now, bool allowStart);
  bool fetching() const { return busy; }
  String configure(JsonVariantConst d);     // {"printers":[{name,host,key,on}]} | {"action":"refresh"}
  void stateJson(JsonObject o, uint32_t now);
  void faults(std::vector<Fault>& out) const;   // Fehler/pausiert als Stoerung

  // Anbindung (setzt das Hauptprogramm)
  std::function<void(const String& key, const String& val, const String& label)> onValue;
  std::function<void(const String& prefix)> onDrop;            // Drucker entfernt/umbenannt
  std::function<void(const String& text)> onFinished;         // Lauftext "Druck fertig"

  // Hilfen (oeffentlich fuer Tests)
  static String slug(const String& name);
  static String url(const String& host);
  static String parse(const String& body, KlipperPrinter& p);   // Fehlertext, leer = ok
  static String duration(float sec);                            // "1:20 h" / "35 min"

private:
  volatile bool busy = false, ready = false;
  int cur = -1;                         // gerade abgefragter Drucker
  String resBody, resErr;
  int resCode = 0;
  String reqUrl, reqKey;
  void* mutex = nullptr;
  void save();
  void apply(KlipperPrinter& p, uint32_t now);
  static void taskFn(void* arg);
  void taskRun();                // die eigentliche Arbeit (siehe .cpp)
};

extern Klipper klip;
