// Link.h - Verbund mehrerer Displays ueber ESP-NOW (Funk, kein Kabel)
//
// Jedes Geraet laeuft als
//   Einzelgeraet  - wie bisher
//   Master        - zeigt selbst an und schickt den Slaves ihr Bild (Zonen, Szenen-Tabelle)
//   Slave         - zeigt nur, was der Master schickt (MQTT/RSS aus, Web-UI nur Einstellungen)
//
// Seriennummer = letzte 3 Byte der MAC (z.B. A1B2C3), steht auch auf dem wartenden Slave.
// Alle Geraete muessen im selben WLAN haengen (gleicher Funkkanal).
// Optionaler Netzschluessel: trennt mehrere Verbuende (keine Verschluesselung).
#pragma once
#include <Arduino.h>
#include <vector>
#include "Json.h"
#include <functional>
#include "Sensor.h"
#include "config.h"
#include "Matrix.h"

class Display;

// Build-Kennung (aus der SHA-256 der Firmware) - unterscheidet auch Staende mit gleicher Versionsnummer
uint32_t fwBuild();
String fwBuildText();                // "a1b2c3d4"

enum LinkRole : uint8_t { ROLE_SOLO = 0, ROLE_MASTER = 1, ROLE_SLAVE = 2 };

#define LINK_MAX_SLAVES 7          // + Master = 8 Zonen
#define LINK_PKT_VER    1
#define LINK_TIMEOUT_MS 8000       // Slave: so lange ohne Master -> Display aus
#define LINK_BEACON_MS  2000
#define LINK_KEEP_MS    1000       // Master: Bild spaetestens so oft wiederholen
#define LINK_TEXT_MAX   640        // Lauftext je Zone (Bytes UTF-8), wird in Stuecken gesendet

struct SlaveInfo {                 // Master: gekoppelter Slave
  String serial;                   // "A1B2C3"
  String name;                     // frei waehlbar
  uint8_t mac[6] = {0};
  uint8_t modules = 12;
  char led = 0;                    // LED-Farbe der Module, meldet der Slave (ab v3.7), 0 = unbekannt
  String fw;
  String owner;                    // laut Beacon gekoppelt mit (Seriennummer), leer = frei
  int8_t rssi = 0;                 // Empfang beim Master
  int8_t rssiSlave = 0;            // Empfang beim Slave (meldet er im Beacon)
  bool compat = true;              // gleiche Protokollversion
  uint32_t seen = 0;
  bool everSeen = false;
  bool peer = false;               // als ESP-NOW-Peer eingetragen
  bool canUpd = false;             // Slave kann Firmware vom Master laden (ab v3.1)
  uint32_t build = 0;              // Build-Kennung (ab v3.2, 0 = aelter)
  bool netUpd = false;             // Slave kann Firmware selbst von GitHub holen (ab v3.23)
  uint8_t mcu = MCU_ESP32C6;      // Chip laut Beacon (ab v3.22; aeltere Firmware gab es nur fuer den C6)
  // Firmware-Update
  uint32_t updT = 0;               // laeuft seit (0 = nicht)
  String updTarget;                // Zielversion
  uint8_t updErr = 0;              // letzter Fehler (Slave meldet ihn im Beacon), 9 = keine Antwort
  bool updQueued = false;
  uint32_t updTry = 0;             // letzter Versuch (Auto-Update: nicht oefter als alle 10 min)
  // Sendezustand
  bool sentText = false;
  uint32_t sentHash = 0, sentT0 = 0, sentT = 0;
  uint8_t sentBright = 255, sentOn = 2, sentBlink = 2, sentRep = 255;
  uint16_t sentSpeed = 0;
  std::vector<uint8_t> sentFrame;
  // Regen (Matrix-Sync)
  bool mxOn = false;
  uint8_t mxPower = 2, mxBright = 255;
  uint32_t mxRev = 0, mxT = 0;
};

struct SeenUnit {                  // Master: per Beacon gefunden ("Slaves suchen")
  String serial;
  uint8_t mac[6];
  uint8_t modules;
  String fw;
  String owner;
  int8_t rssi;
  bool compat;
  bool sameNet;
  uint8_t mcu;
  uint32_t t;
};

// Was der Master fuer eine Zone schickt: fertiges Bild oder Lauftext (rendert der Slave selbst -> ruckelfrei)
struct ZoneOut {
  bool text = false;
  String s;
  int w = 0;
  uint32_t t0 = 0;                 // Startzeit (millis des Masters)
  bool blink = false;
  uint8_t rep = 0;                 // 0 = endlos (Prio), sonst so viele Durchlaeufe, dann dunkel
  uint16_t speed = SCROLL_MS;      // ms pro Pixel
};

// Empfangspuffer: der Empfangs-Callback laeuft im WLAN-Task, verarbeitet wird in loop()
struct LinkRxSlot { uint8_t mac[6]; uint8_t len; int8_t rssi; uint8_t data[250]; };

class Link {
public:
  uint8_t role = ROLE_SOLO;
  String key;                      // Netzschluessel (optional)
  String serial;                   // eigene Seriennummer
  uint32_t rev = 1;                // zaehlt hoch, wenn sich die Slave-Liste aendert
  std::vector<SlaveInfo> slaves;   // Master
  String master;                   // Slave: gekoppelt mit (Seriennummer)
  uint8_t masterMac[6] = {0};

  void load();
  void save();
  void begin(uint8_t modules);     // nach WiFi-Start
  void loop(uint32_t now);         // Empfangspuffer abarbeiten, Beacons
  bool ready() const { return up; }

  // --- Master
  String add(const String& serial, const String& name, bool force);   // Fehlertext, leer = ok
  bool remove(const String& serial);
  bool rename(const String& serial, const String& name);
  bool move(const String& serial, int dir);                          // Reihenfolge (-1/+1)
  bool identify(const String& serial, uint8_t sec = 6);
  // Firmware des Masters an Slaves geben (Slave laedt sie per WLAN vom Master)
  bool autoUpd = false;            // veraltete Slaves automatisch aktualisieren
  char myLed = LED_COLOR;          // eigene LED-Farbe (Hardware), geht im Beacon an den Master
  uint8_t myMcu = BOARD_MCU;     // eigener Chip (Board.h), geht im Beacon an den Master
  String update(const String& serial);   // Fehlertext, leer = gestartet/eingereiht
  int updateAll();                 // alle veralteten einreihen, gibt Anzahl zurueck
  // Build-Kennung vergleichen nur bei gleichem Chip (die Firmware fuer den anderen Chip hat immer eine andere)
  bool outdated(const SlaveInfo& s) const { return s.fw.length() && (s.fw != FW_VERSION || (s.mcu == myMcu && s.build != fwBuild())); }
  bool fwTokenOk(const String& t) const;
  static const char* updErrText(uint8_t e);
  int indexOf(const String& serial) const;
  bool online(const SlaveInfo& s, uint32_t now) const { return s.everSeen && now - s.seen < 6000; }
  // Bild bzw. Lauftext fuer Slave i senden (nur bei Aenderung, sonst alle LINK_KEEP_MS)
  void push(int i, Display& vd, const ZoneOut& o, uint8_t bright, bool on, uint32_t now);
  // Regen (Matrix-Sync) fuer Slave i: Lauf und Lage im Rack, der Slave zeichnet selbst
  void pushMatrix(int i, bool rain, bool on, uint8_t bright, uint32_t now);
  bool slaveRaining(uint32_t now) const;   // Slave: zeichnet gerade Regen

  // --- Slave
  // zeichnet, was der Master geschickt hat. Vor dem ersten Kontakt "SLAVE A1B2C3 - warte",
  // nach Verbindungsverlust (LINK_TIMEOUT_MS) geht das Display aus.
  void slaveDraw(Display& d, uint32_t now);
  void unpair();                   // Slave: Kopplung loesen
  bool updatePending() const { return updPending; }
  // Slave: Master moechte, dass wir Version X selbst von GitHub holen (fwOnline.install im Sketch)
  String takeNetUpdate() { String v = netUpdVer; netUpdVer = ""; return v; }
  void netUpdateFailed(uint8_t e) { updResult = e; beaconT = 0; }   // Fehler im naechsten Beacon melden
  void sendSensor(const EnvReading& r);   // Slave: Messwerte an den Master
  // Master: Messwerte eines Slaves empfangen
  std::function<void(const String& serial, const EnvReading& r)> onSensor;
  // Master: alle erreichbaren Slaves piepen lassen; mit Melodie (RTTTL) spielt der Slave diese statt des Musters
  void beepSlaves(uint8_t pattern, const String& rtttl = "");
  std::function<void(uint8_t pattern, const String& rtttl)> onBeep;   // Slave: Master moechte einen Ton
  void runUpdate(Display& d);      // Slave: Firmware vom Master laden (blockiert, Neustart bei Erfolg)
  bool contact() const { return everRx; }
  bool quietStart = false;         // nach naechtlichem Neustart: bis zum ersten Paket dunkel (max. 60 s)

  void stateJson(JsonObject o, uint32_t now);
  // Empfang (aus dem WLAN-Task bzw. Test): kopiert nur in den Puffer
  void rx(const uint8_t* mac, const uint8_t* data, int len, int rssi);
  // Test: eigene MAC setzen und Sendefunktion umleiten
  void setMac(const uint8_t m[6]);
  static String serialOf(const uint8_t* mac);
  uint32_t txCount = 0, rxCount = 0, txErr = 0;

private:
  static const int RX_SLOTS = 8;
  LinkRxSlot rxBuf[RX_SLOTS];
  volatile uint8_t rxHead = 0, rxTail = 0;
  portMUX_TYPE rxMux = portMUX_INITIALIZER_UNLOCKED;
  uint32_t rxDrop = 0;
  bool up = false;
  uint8_t mac[6] = {0};
  uint8_t myModules = 12;
  uint8_t seq = 0;
  uint32_t netId = 0;
  uint32_t beaconT = 0;
  std::vector<SeenUnit> seen;
  uint32_t fwToken = 0, fwTokenUntil = 0;
  // Slave: angefordertes Update
  bool updPending = false;
  String netUpdVer;
  uint8_t updIp[4] = {0};
  uint16_t updPort = 80;
  uint32_t updToken = 0, updSize = 0;
  uint8_t updResult = 0;
  void updateLoop(uint32_t now);

  // Slave-Zustand
  bool everRx = false;
  uint32_t lastRx = 0;
  int8_t lastRssi = 0;
  bool sText = false;              // Lauftext statt Bild
  std::vector<uint8_t> sFrame;
  String sStr;
  int sW = 0;
  uint32_t sEl0 = 0, sRxT = 0;
  bool sBlink = false;
  uint8_t sRep = 0;
  uint16_t sSpeed = 30;
  uint8_t sBright = 2;
  bool sOn = true;
  uint32_t identUntil = 0;
  // Lauftext in Stuecken zusammensetzen
  uint32_t sHash = 0;
  uint32_t asmHash = 0;
  uint16_t asmTotal = 0;
  uint8_t asmMask = 0, asmParts = 0;
  std::vector<uint8_t> asmBuf;
  int8_t curBright = -1;
  int8_t curPower = -1;
  // Regen vom Master
  bool sMxRain = false, sMxPower = true;
  uint8_t sMxBright = 2, sMxLvl = 0;
  uint32_t sMxRx = 0, sMxLvlT = 0, sMxPkT = 0;
  MxRun sMxRun;
  MxRack sMxRack;

  void handle(const uint8_t* src, const uint8_t* data, int len, int rssi, uint32_t now);
  bool send(const uint8_t* dst, uint8_t type, const uint8_t* body, int len, const uint8_t dstSerial[3]);
  void sendBeacon();
  void sendPair(SlaveInfo& s, bool force);
  bool addPeer(const uint8_t* m);
  void sendText(SlaveInfo& s, const ZoneOut& o, uint8_t bright, bool on, uint32_t now, uint32_t hash);
  void applyPower(Display& d, bool on, uint8_t bright);
};

extern Link verbund;           // "link" ist schon eine POSIX-Funktion
uint32_t linkHash(const String& s);
