// Matrix.h - "digitaler Regen", synchron mit anderen Geraeten (Protokoll: docs/matrix-sync.md, Version 1)
//
// Uebers Netz gehen nur start/stop (je dreimal), optional beat und hello: UDP-Multicast 239.255.77.1:7701
// (oder Broadcast ins eigene Netz). Den Regen rechnet jedes Geraet selbst aus Startzeit, seed und Uhrzeit.
//
// Rack: Master und Slaves bilden eine gemeinsame Flaeche (Master oben, letzter Slave unten, W = breitestes
// Display, schmalere mittig, <gap> Zeilen Luecke). Nur Master bzw. Einzelgeraet hoeren auf UDP; der Master
// schickt jedem Slave per ESP-NOW (T_MATRIX) Lauf, Lage und ob er gerade regnen darf. So rechnen alle mit
// derselben Zeit, und ein Slave ohne Multicast-Empfang laeuft trotzdem mit.
//
// Vorrang: Geruchsalarm, Kurzzeit-Timer (auf den Prio-Displays) und offene Stoerungen liegen ueber dem
// Regen; der laeuft darunter weiter und das Display steigt danach an der richtigen Stelle wieder ein.
// beat: Pegel und Taktschlag lassen die Helligkeit pulsieren (nicht die Tropfen).
#pragma once
#include <Arduino.h>
#include <vector>
#include <functional>
#include "Json.h"

class Display;

#define MX_PORT 7701
#define MX_P_MS 400                  // Zeitfenster je Spalte (ms)

uint32_t mx_mix(uint32_t x);
uint32_t mx_hash(uint32_t seed, uint32_t c, uint32_t n, uint32_t j);

// Ein Durchlauf, wie ihn das Display braucht (Zeiten in millis() dieses Geraets)
struct MxRun {
  bool active = false;
  char id[9] = "";
  uint32_t start = 0;                // millis(), zu dem t = 0 ist
  uint32_t dur = 0;                  // s, 0 = bis stop
  uint32_t seed = 0;
  uint16_t spd = 100;                // %
  uint8_t dens = 60;                 // %
  bool stopping = false;
  uint32_t stopT = 0;                // t beim Stopp (ms)
  uint16_t fade = 1000;              // ms bis zum Ende nach dem Stopp
  int32_t t(uint32_t now) const { return (int32_t)(now - start); }
};

// Lage eines Displays in der Flaeche
struct MxRack {
  uint8_t idx = 0, n = 1, gap = 2;
  uint16_t W = 96;                   // Breite der Flaeche (breitestes Display)
  uint16_t w = 96;                   // eigene Breite
  int H() const { return n * 8 + (n - 1) * gap; }
  int x0() const { return (W - w) / 2; }
  int y0() const { return idx * (8 + gap); }
};

// Zeichnen und Ende (auch fuer den Slave, Link.cpp)
void mxDraw(Display& d, const MxRun& r, const MxRack& k, uint32_t now);
bool mxFinished(const MxRun& r, const MxRack& k, uint32_t now);
bool mxVisible(const MxRun& r, const MxRack& k, uint32_t now);   // laeuft und t >= 0
// Helligkeit: + Stufen durch beat (Pegel 0..255, Taktschlag)
uint8_t mxBoost(uint8_t lvl, uint32_t lvlT, uint32_t pkT, uint32_t now);

struct MxPeer {
  String src, kind, grp, ver, ip;
  uint32_t seen = 0;
};

class Matrix {
public:
  // Einstellungen (Flash "mx")
  bool on = true;                    // am Sync teilnehmen
  String net;                        // Netzname, leer = nur Pakete ohne net
  bool bcast = false;                // Broadcast statt Multicast
  uint8_t gap = 2;                   // Luecke im Rack (Zeilen)
  bool hello = true;
  String group = "rack";
  uint16_t defDur = 60, defSpd = 100;
  uint8_t defDens = 60;

  MxRun run;
  MxRack rack;                       // vom Sketch gesetzt (Master/Einzelgeraet)
  uint8_t lvl = 0;                   // beat
  uint32_t lvlT = 0, pkT = 0;
  uint32_t rev = 0;                  // zaehlt bei start/stop/beat hoch (Master -> Slaves senden)
  String runSrc;                     // wer gestartet hat
  std::vector<MxPeer> peers;
  uint32_t rxCount = 0, txCount = 0, rxDrop = 0;

  std::function<String()> srcName;   // eigener Name (Hostname)
  std::function<bool()> canListen;   // false = Slave (hoert nicht selbst)
  std::function<void(bool started)> onRun;   // Start/Stopp (MQTT/ioBroker melden)

  void begin();
  void loop(uint32_t now);
  String start(uint32_t dur, uint16_t spd, uint8_t dens, const String& grp);   // Fehlertext
  String stop(uint16_t fade);
  void handle(const char* data, int len, const String& fromIp, uint32_t now);   // ein Paket (auch Tests)
  String configure(JsonVariantConst d);
  void stateJson(JsonObject o, uint32_t now) const;
  bool visible(uint32_t now) const { return mxVisible(run, rack, now); }
  uint8_t boost(uint32_t now) const { return mxBoost(lvl, lvlT, pkT, now); }

private:
  struct Out { String msg; uint32_t at; };
  std::vector<Out> outq;
  char seenStart[6][9] = {}, seenStop[6][9] = {};
  uint8_t seenStartI = 0, seenStopI = 0;
  bool udpUp = false, udpBcast = false;
  uint32_t helloT = 0, tUdp = 0;
  void load();
  void save();
  void udpOpen();
  void sendNow(const String& msg);
  void send3(const String& msg, uint32_t now);
  bool seen(char (*ring)[9], uint8_t& idx, const char* id);
  void sendHello();
  String baseJson(const char* cmd) const;
};

extern Matrix mx;
