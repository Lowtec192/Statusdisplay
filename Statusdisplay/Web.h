// Web.h - Web-UI, REST-API und Firmware-Update ueber WLAN
//
//   http://<ip>/            Bedienoberflaeche
//   Zugriff: Benutzer/Passwort (Basic-Auth) ODER API-Schluessel als Header "X-API-Key" bzw. ?apikey=...
//   Schreibende Endpunkte nehmen JSON im Body ODER Parameter (?text=Hallo&prio=1) - auch per GET.
//   GET  /api               Uebersicht aller Endpunkte
//   GET  /api/svc           alle Dienste mit Werten
//   POST /api/svc/<key>     Wert setzen: Body wie MQTT (42 / ok / {"v":42,"s":"warn"}) oder ?v=42&s=ok&t=21°
//   POST /api/airrohr       Feinstaubsensor (Sensor.Community-Firmware, "An eigene API senden")
//   GET  /api/sensor        zuletzt empfangene Sensorwerte
//   GET  /api/inbox         zuletzt per MQTT/REST empfangene svc-Werte (POST: leeren, gemerkte bleiben)
//   POST /api/pin           {"list":"inbox"|"sensor","key":"..","pin":true} - Wert merken (ueberlebt Neustart)
//   POST /api/apikey        {"action":"new"} / {"action":"clear"}
//   GET  /api/state         Zustand als JSON
//   GET  /api/frame         aktuelles Displaybild (Live-Vorschau), ?zone=N / ?zone=all im Verbund
//   GET/POST /api/link      Verbund (Rolle, Slaves suchen/hinzufuegen/entfernen/identifizieren)
//   GET/POST /api/scenes    Verbund: Szenen-Tabelle (welche Zone zeigt wann was)
//   POST /api/text          {"text":".."}  bzw. Prio: {"text":"..","prio":true,"blink":true}
//                           Prio beenden: {"text":"","prio":true}
//   POST /api/cmd           {"mode":"auto"} / {"brightness":5} / {"clear":true} / {"prio_clear":true}
//                           {"services_on":true} / {"text_on":false} / {"rss_on":true}
//   POST /api/rss           wie MQTT cmd/rss
//   POST /api/rss_refresh
//   GET  /api/services      Dienste-Konfiguration + Icons
//   POST /api/services      {"services":[{"key":"pv","icon":"sun","type":"bar","min":0,"max":10000,"timeout":300}, ...]}
//                           oder {"reset":true} fuer die Werkseinstellung aus config.h
//   GET  /settings          Einstellungsseite
//   GET/POST /api/settings  WLAN, Antenne, Geraetename, MQTT (POST -> speichern + Neustart; {"reset":true})
//   GET/POST /api/schedule  Helligkeit + Zeitplan (sofort wirksam, kein Neustart; {"reset":true})
//   POST /api/scan, GET /api/scan   WLAN-Suche
//   POST /api/reboot
//   POST /update            Firmware (.bin) hochladen, danach Neustart
//   ArduinoOTA              Upload direkt aus der Arduino IDE (Netzwerk-Port)
#pragma once
#include <Arduino.h>
#include "Json.h"

// Anteil der Zeit, in der loop() arbeitet (0..100 %), gemessen im Sketch, Mittel ueber 2 s
extern float g_loopLoad;
// Anteile an der Last der Hauptschleife (in %), Reihenfolge wie LOAD_NAMES in Web.cpp
enum { LOAD_WEB, LOAD_NET, LOAD_LINK, LOAD_SENSOR, LOAD_DRAW, LOAD_SHOW, LOAD_OTHER, LOAD_PARTS };
extern float g_loadPart[LOAD_PARTS];
extern float g_loopMaxMs;          // laengster Durchlauf im letzten Messfenster
extern float g_fps;                // gezeichnete Bilder je Sekunde
extern uint32_t g_testUntil;        // Testbild bis (millis), 0 = aus

class Display;
class Net;
class Rss;
class App;

class WebUi {
public:
  WebUi(Display& d, Net& n, Rss& r, App& a) : d(d), net(n), rss(r), app(a) {}
  void begin();
  void loop();
  bool updating() const { return otaActive; }   // waehrend Update keine normale Anzeige

private:
  Display& d;
  Net& net;
  Rss& rss;
  App& app;
  bool started = false;
  bool otaActive = false;
  bool uploadOk = false;
  bool uploadAuth = false;
  String uploadErr;
  int lastPct = -1;
  uint32_t restartAt = 0;
  String pendingRestart;             // gespeichert, wirkt aber erst nach einem Neustart ("WLAN, Hardware")
  void needRestart(const char* what);
  void replySaved(bool restartNeeded); // {"ok":true,"restart":..,"pending":".."}

  void startServer();
  void applyOta(bool wasOn, const String& oldPass);   // OTA an/aus bzw. neues Passwort ohne Neustart
  bool auth();
  bool authOk();                     // ohne Rueckfrage: Basic-Auth oder API-Schluessel
  void handleSvc(const String& key);
  void handleApiIndex();
  void progress(const char* label, int pct);
  void handleState();
  void handleStatus();             // kompakter Gesamtzustand fuer Integrationen (ioBroker-Adapter)
  void handleFrame();
  void handleLink();
  void handleHw();
  void handleFw();
  void handleBeepPost();
  // Selbstueberwachung: Sockets/Speicher pruefen, Webserver neu starten bzw. Neustart, Messwerte per MQTT
  void health(uint32_t now);
  uint32_t reqCount = 0, hcT = 0, diagT = 0;
  uint8_t sockBad = 0, memBad = 0;
  bool serverRestarted = false;
public:
  void diagJson(JsonObject o);
private:
  void handleSettingsGet();
  void handleSettingsPost();
  void handleText();
  void handleCmd();
  void handleRss();
  void handleServicesGet();
  void handleServicesPost();
  void handleUploadData();
  void handleUploadDone();
  void reply(bool ok, const String& msg = "");
};
