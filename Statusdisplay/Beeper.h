// Beeper.h - Summer fuer Fehler und Stoerungen
//
// Beeper   spielt Tonfolgen ohne die Hauptschleife zu blockieren:
//          passiver Summer (Piezo) per PWM (LEDC) mit Tonhoehe und Lautstaerke,
//          aktiver Summer (eigener Oszillator) nur an/aus - HIGH = an oder LOW = an (Module mit Transistor).
//          Jedes Tonmuster kann durch eine RTTTL-Melodie ersetzt werden (alte Nokia-Klingeltoene,
//          "Name:d=4,o=5,b=120:c,e,g"); der aktive Summer piept dann nur den Rhythmus.
// Alerts   (Master/Einzelgeraet) sammelt Stoerungen (Dienst meldet Fehler, Dienst veraltet, Geruchsalarm,
//          Slave weg, MQTT weg), piept bei neuen Stoerungen, wiederholt bis zum Quittieren und
//          laesst auf Wunsch auch die Slaves mitpiepen.
// Quittieren: Web-UI, MQTT cmd/beep "ack", REST /api/beep {"ack":true} oder BOOT-Taste kurz druecken.
#pragma once
#include <Arduino.h>
#include "Json.h"
#include <functional>
#include <vector>

enum BeepPattern : uint8_t { BEEP_NONE = 0, BEEP_INFO = 1, BEEP_OK = 2, BEEP_FEHLER = 3, BEEP_STOERUNG = 4, BEEP_ALARM = 5 };
enum BuzzerType : uint8_t { BUZ_PASSIVE = 0, BUZ_ACTIVE_HIGH = 1, BUZ_ACTIVE_LOW = 2 };
static const int RTTTL_MAX = 400;              // Zeichen je Melodie
static const int RTTTL_LINK_MAX = 220;         // passt in ein Funkpaket an die Slaves
const char* beepName(uint8_t p);
uint8_t beepFromName(const String& s);         // 0 = unbekannt

class Beeper {
public:
  void begin(int8_t pin, uint8_t volume, uint8_t type = BUZ_PASSIVE);   // pin < 0 = kein Summer; volume 1..3
  void setVolume(uint8_t volume);
  void play(uint8_t pattern);                   // eigene Melodie, falls gesetzt, sonst eingebautes Muster
  bool playRtttl(const String& s);              // false = nicht lesbar
  // RTTTL pruefen: Fehlertext oder leer; notes = Zahl der Noten
  static String rtttlCheck(const String& s, int* notes = nullptr);
  String melody[BEEP_ALARM + 1];                // eigene Melodien je Muster (leer = eingebaut)
  void loadMelodies();
  void saveMelodies();
  uint8_t type() const { return btype; }
  bool active() const { return btype != BUZ_PASSIVE; }
  void stop();
  void loop(uint32_t now);
  bool present() const { return pin >= 0; }
  int8_t gpio() const { return pin; }
  void end();                                   // Summer-Pin freigeben (Wechsel ohne Neustart)
  bool busy() const { return idx < len; }

private:
  int8_t pin = -1;
  uint8_t btype = BUZ_PASSIVE;
  uint32_t duty = 0;
  struct Step { uint16_t f, ms; };
  Step seq[RTTTL_MAX / 2];                       // RTTTL braucht je Note mind. 2 Zeichen
  uint16_t len = 0, idx = 0;
  void add(uint16_t f, uint16_t ms) { if (len < sizeof(seq) / sizeof(seq[0])) seq[len++] = {f, ms}; }
  void start();
  static bool parse(const String& s, Beeper* out, int* notes, String* err);
  uint32_t tStep = 0;
  void tone(uint16_t f);
};

struct Fault {
  String key;          // eindeutig, z.B. "svc:server", "slave:A1B2C3"
  String text;         // fuer Anzeige/MQTT
  uint8_t level;       // BEEP_STOERUNG oder BEEP_ALARM (Geruch)
};

class Alerts {
public:
  // Einstellungen (Flash "beep")
  bool on = true;
  bool evSvcErr = true;      // Dienst meldet Fehler ("s":"err")
  bool evStale = false;      // Dienst veraltet (Timeout)
  bool evSmell = true;       // Geruchsalarm
  bool evSlave = true;       // Slave nicht erreichbar
  bool evMqtt = false;       // MQTT laenger getrennt
  bool evPrio = false;       // Prio-Text beginnt (einmal, ohne Quittieren)
  bool evPrinter = true;     // 3D-Drucker (Klipper): Fehler oder pausiert
  uint8_t repeatMin = 15;    // offene Stoerung wiederholen, 0 = nur einmal
  bool quiet = true;         // Display aus (Zeitplan/Modus) -> stumm, ausser Geruchsalarm
  bool slaves = true;        // Slaves mit Summer piepen mit

  // Anbindung (setzt das Hauptprogramm)
  std::function<void(std::vector<Fault>&, uint32_t now)> collect;   // aktuelle Stoerungen liefern
  std::function<void(uint8_t pattern)> sound;                        // Ton ausgeben (eigener + Slaves)
  std::function<bool()> displayOn;
  std::function<void(const String& json)> onChange;                 // MQTT "faults"

  void load();
  void save();
  void loop(uint32_t now);
  void ack();                        // Quittieren: bis zur naechsten neuen Stoerung Ruhe
  void prioStarted();
  void json(JsonObject o, uint32_t now) const;
  String fromJson(JsonVariantConst d);
  bool pending() const { return unacked; }
  const std::vector<Fault>& list() const { return faults; }

private:
  std::vector<Fault> faults;
  std::vector<uint32_t> since;
  bool unacked = false;
  uint32_t tCheck = 0, tLastBeep = 0;
  uint8_t worst() const;
  void beep(uint8_t p, uint32_t now, bool force);
};

extern Beeper beeper;
extern Alerts alerts;
