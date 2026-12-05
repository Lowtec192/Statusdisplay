// Rss.h - mehrere RSS/Atom-Feeds im Hintergrund-Task holen, Schlagzeilen reihum bereitstellen
//
// Konfiguration per MQTT cmd/rss oder Web-UI (wird im Flash/NVS gespeichert), alle Felder optional:
//   {"enabled":true, "interval":15, "items":8, "per_cycle":2,
//    "feeds":[{"name":"Tagesschau","url":"https://www.tagesschau.de/xml/rss2/","enabled":true},
//             {"name":"heise","url":"https://www.heise.de/rss/heise-top-atom.xml"}]}
//   Altes Format {"url":"..","name":".."} setzt den ersten Feed.
//   statusdisplay/cmd/rss_refresh  beliebig -> sofort neu laden
// Status: statusdisplay/rss/state  {"ok":..,"count":..,"error":"..","feeds":[...]}
#pragma once
#include <Arduino.h>
#include <vector>
#include <functional>
#include "Json.h"

class Net;

static const int MAX_FEEDS = 6;

struct FeedCfg {
  String url;
  String name;           // Praefix vor den Schlagzeilen
  bool enabled = true;
};

struct RssCfg {
  bool enabled = false;  // Hauptschalter
  int interval = 15;     // Minuten zwischen zwei Abrufen (alle Feeds)
  int items = 8;         // Titel je Feed
  int perCycle = 2;      // Titel pro News-Durchlauf
  std::vector<FeedCfg> feeds;
};

class Rss {
public:
  void begin(Net* net);
  void loop(bool allowStart);        // aus loop(): startet Abruf, meldet Ergebnis
  String configure(const String& json);   // Fehlertext, leer = ok
  void refresh() { neverFetched = true; }
  bool refreshPending() const { return neverFetched; }   // "jetzt abrufen" oder noch nie geladen
  bool active() const;
  bool fetching() const { return busy; }   // Abruf laeuft (TLS belegt viel Speicher)
  bool hasItems();
  String nextText();                 // per_cycle Schlagzeilen des naechsten Feeds, leer wenn keine
  void stateJson(JsonObject o);      // fuer die Web-UI

private:
  struct FeedState {
    std::vector<String> items;
    String error;
    size_t pos = 0;
    bool fetched = false;
  };

  Net* net = nullptr;
  RssCfg cfg;
  std::vector<FeedState> st;         // parallel zu cfg.feeds
  size_t feedPos = 0;                // welcher Feed als naechstes dran ist
  uint32_t lastFetch = 0;
  bool neverFetched = true;
  bool anyError = false;
  volatile bool busy = false;
  volatile bool resultReady = false;
  void* mutex = nullptr;
  uint32_t generation = 0;           // verwirft Ergebnisse nach Konfig-Wechsel

  // Uebergabe an/vom Task
  uint32_t taskGeneration = 0;
  std::vector<FeedCfg> taskFeeds;
  int taskMax = 8;
  std::vector<std::vector<String>> resItems;
  std::vector<String> resErr;

  void load();
  void save();
  bool due() const;
  void startFetch();
  static void taskFn(void* arg);
  void taskRun();                // die eigentliche Arbeit (siehe .cpp)
  void lock();
  void unlock();
};

// --- frei testbare Teile (ohne Netz) ---
// Liest per read(buf, maxLen) (liefert Anzahl Bytes, 0 = Ende) und gibt bis zu maxItems Titel zurueck.
typedef std::function<int(char* buf, int maxLen)> ReadFn;
std::vector<String> rssParse(ReadFn read, int maxItems);
String rssClean(const char* s, int len);
