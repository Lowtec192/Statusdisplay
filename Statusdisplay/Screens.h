// Screens.h - Anzeige-Logik: Uhr, Uebersicht, Lauftext, News
#pragma once
#include <Arduino.h>
#include <deque>
#include <map>
#include <vector>
#include <memory>
#include <functional>
#include "config.h"
#include "Json.h"
#include "Link.h"
#include "Beeper.h"

#define MAX_STEPS 12               // Szenen-Tabelle: Schritte

class Display;
class Net;
class Rss;

struct ServiceCfg {
  String key;
  String icon;
  SvcType type = SVC_BAR;
  float min = 0;
  float max = 100;
  uint32_t timeout = 0;
  int8_t dec = -1;       // Nachkommastellen (-1 = automatisch)
  String unit;           // Einheit hinter dem Wert, z.B. "°", "%"
  uint8_t page = 1;      // Uebersichtsseite 1..MAX_PAGES
  String src;            // Quelle: Messwert vom Feinstaubsensor (z.B. "SDS_P2"), leer = MQTT/REST
  uint16_t span = 60;    // Verlauf: Zeitraum in Minuten (15..1440)
  String iob;            // ioBroker-Datenpunkt (ueber den Adapter, ab 3.35), leer = keiner
  uint8_t iobMode = 0;   // wie der Wert gilt: IOB_AUTO .. IOB_INVERT
};
enum IobMode : uint8_t { IOB_AUTO = 0, IOB_VALUE, IOB_TEXT, IOB_STATUS, IOB_INVERT };

struct PageCfg {
  String name;           // wird beim Seitenwechsel kurz eingeblendet (leer = nicht)
  bool on = true;        // im Auto-Wechsel zeigen
};

struct InboxEntry {     // zuletzt per MQTT/REST empfangener Wert fuer svc/<key>
  String key;
  String payload;
  const char* via;
  uint32_t t;
  uint32_t count;
};

struct SensorValue {
  String type;
  String value;
  uint32_t t;
  bool seen = true;      // false: gemerkt, aber seit dem Start noch nicht empfangen
  String label;          // Rack-Sensor: "Oben – Temperatur °C" (leer = Feinstaubsensor)
};

struct ServiceState {
  ServiceCfg cfg;
  bool hasV = false;
  float v = 0;
  String t;              // Text (leer = keiner)
  String s;              // "ok" / "warn" / "err" / ""
  String icon;           // Icon aus dem Wert ({"i":"rain"}), leer = Icon des Dienstes
  uint32_t seen = 0;
  bool everSeen = false;
  void update(const String& payload);
  bool stale(uint32_t now) const;
  String label() const;
  const String& iconName() const { return icon.length() ? icon : cfg.icon; }
  // Verlauf (SVC_GRAPH): GRAPH_POINTS Mittelwerte, neuester hinten, NAN = keiner
  std::vector<float> hist;
  uint32_t histT = 0;
  float acc = 0;
  uint16_t accN = 0;
  void graphTick(uint32_t now);
};

struct TextItem {
  String s;
  int rep;
  bool prio;
  bool news = false;                 // Schlagzeilen aus dem RSS-Feed
  uint16_t speed = 0;                // ms pro Pixel, 0 = Einstellung (App::scrollMs)
};

struct Ticker {                    // laufender Text in einer Zone (Lauftext oder Schlagzeile)
  bool on = false;
  TextItem it;
  int w = 0;
  uint32_t t0 = 0;
};

// Zone = ein Display im Verbund. Zone 0 ist immer das eigene Display ("M"),
// die weiteren sind virtuelle Bilder, die per Funk an die Slaves gehen.
struct Zone {
  String id;                         // "M" oder Seriennummer des Slaves
  Display* d = nullptr;
  std::unique_ptr<Display> own;      // virtuelles Display (Slaves)
  String content;                    // auto / clock / pages / p1..p6 / news / blank
  Ticker tk;
  int newsLeft = -1;                 // "bis Text durch": noch zu zeigende Schlagzeilen (-1 = beliebig)
  int page = 0;                      // gezeigte Uebersichtsseite
  uint32_t pageT0 = 0;
  uint32_t redrawT = 0;
  bool force = true;
  ZoneOut out;                       // fuer den Funk: Bild oder Lauftext
};

struct SceneStep {
  bool untilText = false;            // false: feste Dauer, true: bis alle Texte durch sind
  uint16_t sec = 10;                 // Dauer (bzw. Dauer, wenn im Schritt gar kein Text laeuft)
  std::vector<std::pair<String, String>> c;   // Zone-ID -> Inhalt
};

class App {
public:
  App(Display& d, Net& n, Rss& r);
  void begin();                      // Dienste aus dem Flash laden
  // Dienste setzen: JSON-Array (oder {"services":[...]}). Gibt Fehlertext zurueck, leer = ok
  String setServices(const String& json, bool persist = true);
  void resetServices();              // Werkseinstellung aus config.h
  void servicesJson(JsonObject o);   // {"services":[...],"pages":[...],"page_sec":..,"page_titles":..}
  // Feinstaubsensor (Sensor.Community-Firmware, "An eigene API senden"): Gibt Anzahl Werte zurueck
  int sensorInput(JsonVariantConst d);
  void dropSensors(const String& prefix);   // nicht gemerkte/genutzte Werte mit diesem Praefix vergessen
  // Rack-Sensoren (BME280/680 im Verbund): Wert unter eigenem Namen in die Quellen-Liste
  void putSensor(const String& type, const String& val, const String& label, uint32_t ageSec = 0);   // ageSec: Messung ist so alt
  void setAlarm(const String& text);
  // Nach naechtlichem Neustart: dunkel bleiben, bis die Uhrzeit bekannt ist (dann entscheidet der Zeitplan)
  void quietStart() { holdDark = true; curOn = false; }
  std::function<void()> onPrio;       // Prio-Text beginnt (Beeper)
  // Stoerungen fuer den Beeper: Dienste mit "s":"err" bzw. veraltet
  void serviceFaults(std::vector<Fault>& out, bool withStale, uint32_t now) const;  // Geruchsalarm: verdraengt alles wie ein Prio-Text, leer = aus
  // Wert fuer svc/<key> (auch ohne passenden Dienst): wird in der Eingangsliste vermerkt.
  // Gibt true zurueck, wenn ein Dienst dazu existiert.
  bool svcInput(const String& key, const String& payload, const char* via);
  void inboxJson(JsonObject o);
  void inboxClear();                 // gemerkte Eintraege bleiben
  // "Merken": Eintrag wird nie verdraengt und steht nach Neustart wieder in der Liste (nur Name im Flash)
  bool setPin(const String& list, const String& key, bool on);   // list: "inbox" / "sensor"
  void sensorJson(JsonObject o);
  void onMessage(const String& sub, const String& payload);
  void update();
  bool tickerRunning() const;
  // --- Verbund
  void setLink(Link* l) { link = l; zonesRev = 0; }
  String setScenes(const String& json, bool persist = true);   // Fehlertext, leer = ok
  void scenesJson(JsonObject o);
  int zoneCount() const { return zones.size(); }
  // leuchtet irgendein Display (Master oder Slave)? Sonst braucht z. B. niemand neue Schlagzeilen
  bool anyLit() const { for (size_t i = 0; i < zones.size(); i++) if (zoneOn(i)) return true; return false; }
  bool zoneLit(int i) const { return i >= 0 && i < (int)zones.size() && zoneOn(i); }
  Display* zoneDisplay(int i) { return i >= 0 && i < (int)zones.size() ? zones[i].d : nullptr; }
  String zoneName(int i) const;
  bool prioActive() const { return prioText.length() > 0 || alarmText.length() > 0; }
  // Eigener Prio-Text je Display (Zone): zone = "M"/"Master", Seriennummer oder Name des Slaves.
  // Leerer Text beendet ihn. Rueckgabe: Fehlertext, leer = ok.
  String setZonePrio(const String& zone, const String& text, bool blink, uint16_t speed = 0);
  String zonePrioText(const String& id) const {
    auto it = ownPrio.find(id);
    return it == ownPrio.end() ? String("") : it->second.t;
  }
  bool textEnabled() const { return textOn; }
  // Lauftext-Tempo fuer alle Texte (ms pro Pixel); einzelne Texte koennen per "speed" abweichen
  uint16_t scrollMs = SCROLL_MS;
  uint16_t prioSpeed = 0;            // Tempo des gemeinsamen Prio-Texts (0 = Einstellung)
  String setScrollMs(int ms);
  uint16_t speedOf(uint16_t s) const { return s ? s : scrollMs; }
  static bool speedOk(int ms) { return ms >= SCROLL_MIN && ms <= SCROLL_MAX; }
  // ioBroker (Adapter per WebSocket): Wert eines Datenpunkts an die Dienste, die ihn nutzen
  void putIob(const String& id, const String& val);
  void iobIds(std::vector<String>& out) const;
  void iobFresh(uint32_t now);       // Adapter verbunden: zugeordnete Dienste gelten als aktuell
  // Text fuer den Dienst aus einem ioBroker-Wert (wie frueher der Adapter); false = passt nicht
  static bool iobPayload(const String& val, uint8_t mode, String& out);
  static const char* iobModeName(uint8_t m);
  String pokeSig() const;            // Abdruck des Zustands fuer ioBroker (aendert er sich: neu abfragen)
  bool hasService(const String& key) const {
    for (auto& s : svc) if (s.cfg.key == key) return true;
    return false;
  }
  // Kurzzeit-Timer (Kuechenwecker): laeuft auf den Prio-Displays, am Ende Ton bis zum Quittieren (max. 1 min)
  String timerStart(int32_t sec, const String& name);   // Fehlertext, leer = ok
  void timerStop();
  bool timerAck();                   // Klingeln beenden; true = es hat geklingelt
  bool timerRunning() const { return timerEndT != 0; }
  bool timerRinging() const { return timerRingT != 0; }
  int32_t timerLeft(uint32_t now) const;   // Sekunden (aufgerundet), 0 = keiner
  void timerJson(JsonObject o, uint32_t now) const;
  String timerCommand(const String& payload);   // MQTT/REST: "10" (min), "90s", "5m", "1:30", "stop", "ack", JSON
  static int32_t parseDuration(const String& s);   // Sekunden, -1 = unlesbar
  // Aktionen (Taster): ack, display, mode, page, bright, timer, prio_clear, beep; Fehlertext oder ""
  String runAction(const String& act, const String& arg);
  void stepPage();                   // naechste Seite der Uebersicht (Auto-Wechsel: zur Uebersicht)
  bool mxOnZone(size_t i, uint32_t now) const;   // digitaler Regen auf Zone i
  void mxRackSync();                 // Lage im Rack an mx geben (Zonen = Master + Slaves)
  String modeBefore;                 // fuer "Display an/aus"
  std::function<void()> onTimerBeep;
  std::function<void()> onAck;        // "quittieren" (BOOT-Taste, REST, MQTT): auch Timer, Muell-Erinnerung
  const String& prioTextNow() const { return prioText; }  // Ton am Ende (Hauptprogramm: Summer + Slaves)
  void stateJson(JsonObject o);      // fuer die Web-UI
  int scheduleRule() const { return schedRule; }   // gerade greifende Zeitplan-Regel, -1 = Grundhelligkeit
  bool scheduleOff() const { return schedOff; }

private:
  Display& disp0;                    // eigenes Display (Zone 0)
  Link* link = nullptr;
  std::vector<Zone> zones;
  uint32_t zonesRev = 0;
  std::vector<SceneStep> steps;
  std::vector<String> prioZones{"*"};  // Zonen fuer den Prio-Text ("*" = alle)
  std::vector<String> textZones{"M"};  // Zonen fuer Lauftexte
  int stepIdx = -1;
  uint32_t stepT0 = 0;
  void loadScenes();
  void syncZones();
  void planZones(uint32_t now);
  void startStep(int k, uint32_t now);
  bool stepDone(uint32_t now);
  void setContent(Zone& z, const String& c, uint32_t now);
  void feedQueue(uint32_t now);
  void drawZone(size_t i, uint32_t now);
  String autoStep(Zone& z, uint32_t now);
  void publish(uint32_t now);
  bool zoneIn(const std::vector<String>& list, size_t i) const;
  bool setupActive() const;
  bool covered(size_t i) const;      // Zone zeigt gerade Prio/Setup
  bool zonePrioActive(size_t i) const;   // Zone zeigt Geruchsalarm, eigenen oder gemeinsamen Prio-Text
  bool zoneOn(size_t i) const;       // Zone leuchtet (Modus, Zeitplan, Prio weckt nur ihr Display)
  String resolveZone(const String& z) const;   // "M" / Seriennummer, "" = unbekannt
  void forceAll();
  uint32_t timerEndT = 0, timerRingT = 0, timerBeepT = 0, timerDur = 0;
  String timerName;
  bool timerActive() const { return timerEndT || timerRingT; }
  void timerLoop(uint32_t now);
  void drawTimer(Display& d, uint32_t now);
  Net& net;
  Rss& rss;
  std::vector<ServiceState> svc;
  PageCfg pages[MAX_PAGES];
  uint16_t pageSec = OVERVIEW_SEC;   // Anzeigedauer je Seite
  bool pageTitles = true;            // Seitennamen kurz einblenden
  uint8_t sepStyle = 1;              // Trenner zwischen Feldern: 0 aus, 1 Punkte, 2 Linie
  uint8_t align = 1;                 // Werte: 0 rechts, 1 mittig, 2 direkt am Icon
  int nextPage(int after) const;     // naechste aktive Seite > after, 0 = keine
  int pageCount(int p) const;
  std::vector<SensorValue> sensorVals;
  std::vector<InboxEntry> inbox;
  std::vector<String> pinInbox, pinSensor;
  void loadPins();
  void savePins();
  bool isPinned(const std::vector<String>& v, const String& k) const {
    for (auto& x : v) if (x == k) return true;
    return false;
  }
  bool usedAsSrc(const String& type) const {
    for (auto& s : svc) if (s.cfg.src == type) return true;
    return false;
  }
  String sensorId, sensorFw;
  uint32_t sensorT = 0;
  String mode = MODE;
  int brightOverride = -1;
  int curBright = -1;
  int curSetB = -1;                  // zuletzt ans Display gegeben (mit beat)
  bool curOn = true;
  bool holdDark = false;
  bool schedOff = false;
  bool baseOn = true;                // Modus nicht "off" und kein ruhiger Start
  int schedRule = -1;
  std::deque<TextItem> queue;

  // Schalter "aktiv" (im Flash gespeichert)
  bool svcOn = true;                 // Uebersicht im Auto-Wechsel
  bool textOn = true;                // normale Lauftexte anzeigen

  // Prio-Text: steht dauerhaft, bis er geloescht wird (im Flash gespeichert)
  String prioText;
  struct OwnPrio { String t; bool blink = false; int w = 0; uint32_t t0 = 0; uint16_t speed = 0; };
  std::map<String, OwnPrio> ownPrio;  // Zone-ID -> eigener Prio-Text (im Flash als JSON "zprio")
  void saveZonePrio();
  void stopTicksFor(size_t i);       // laufenden Lauftext der Zone spaeter nochmal zeigen
  String alarmText;
  int alarmW = 0;
  uint32_t alarmT0 = 0;
  bool prioBlink = false;
  int prioW = 0;
  uint32_t prioT0 = 0;

  String screen = "clock";           // Auto-Wechsel (Zone 0): clock / overview / news
  uint32_t screenT = 0;

  void addText(const String& payload);
  void setPrio(const String& text, bool blink, uint16_t speed = 0);
  void drawLoop(Zone& z, const String& s, int w, uint32_t t0, uint32_t now, bool blink, uint16_t speed = 0);
  String setupMsg;
  int setupW = 0;
  void saveFlags();
  bool startNews(Zone& z, uint32_t now);
  void startTick(Zone& z, const TextItem& it, uint32_t now);
  void drawTick(Zone& z, uint32_t now);
  void endTick(Zone& z);
  void drawClock(Display& d);
  void drawOverview(Display& d, int page, uint32_t pageT0, uint32_t now);
  void drawGraph(Display& d, const ServiceState& s, int x0, int x1);
  void drawConn(Display& d, uint32_t now);
  void updatePower();
};
