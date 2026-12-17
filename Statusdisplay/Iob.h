// Iob.h - Verbindung zum ioBroker-Adapter (esp32-4848s040 ab 0.4.0) per WebSocket, Port 81
//
// Gleiches Protokoll wie das Wandpanel (Lowtec192/ESP32-4848S040), damit ein Adapter beide fuehrt:
//   Client -> Display  {"t":"hello","role":"adapter","key":"<API-Schluessel>","user":..,"pass":..}
//                      {"t":"hello","role":"ui","key":"<Token aus /api/wstoken>"}    (Web-Oberflaeche)
//   Display -> Client  {"t":"info","device":"statusdisplay","version":..,"name":..,"serial":..,"ids":[..]}
//   Adapter -> Display {"t":"vals","v":{"id":"wert",..}}  {"t":"val","id":..,"val":..}   Werte als Text
//   Display -> Adapter {"t":"ids","ids":[..]}       Dienste/Taster geaendert -> neu abonnieren
//                      {"t":"set","id":..,"val":..} Taster -> Datenpunkt setzen (Adapter wandelt nach common.type)
//                      {"t":"poke"}                 Zustand geaendert -> Adapter holt /api/status gleich
//   Web-UI -> Display  {"t":"objq","req":..,"q":..,"type":..,"write":..,"room":..,"adapter":..}
//                      Datenpunkt-Suche: geht mit "to" (Client-Nummer) an den Adapter
//   Adapter -> Display {"t":"objr","to":n,...}      Antwort, wird ungeparst an Web-UI-Client n weitergereicht
//                                                   ("t" und "to" muessen vorne stehen)
// Nur auf Master/Einzelgeraet - Slaves bekommen alles ueber den Master.
#pragma once
#include <Arduino.h>
#include <functional>
#include <map>
#include <vector>
#include "Json.h"

#define IOB_ID_MAX 200          // laengste ioBroker-ID, die wir annehmen
#define IOB_OBJR_MAX 8192       // groesste Suchantwort, die weitergereicht wird

class Iob {
public:
  // Datenpunkte, die das Display gerade braucht (Dienste, Taster)
  std::function<void(std::vector<String>& out)> collectIds;
  std::function<void(const String& id, const String& val)> onValue;   // Wert aus ioBroker
  std::function<String()> sig;   // Zustandsabdruck: aendert er sich, bekommt der Adapter "poke"
  // Anmeldung pruefen (Hauptprogramm: Zugang aus den Einstellungen)
  std::function<bool(const String& key, const String& user, const String& pass)> adapterAuth;
  std::function<bool()> uiOpen;  // Web-UI ohne Token erlaubt (Anmeldung aus)
  String serial;                 // Seriennummer (letzte 3 Byte der MAC), setzt das Hauptprogramm

  void begin(uint16_t port);
  bool running() const { return started; }
  void loop(uint32_t now);
  bool adapterConnected() const;
  uint8_t clientCount() const;
  // Datenpunkt setzen (Taster). Fehlertext, leer = gesendet
  String set(const String& id, const String& val);
  // "toggle" -> Gegenteil des bekannten Werts; sonst val unveraendert
  String resolveValue(const String& id, const String& val) const;
  const String* value(const String& id) const;
  const String& token() const { return tok; }
  uint16_t port() const { return wsPort; }
  void statusJson(JsonObject o, uint32_t now) const;
  static bool isTrue(const String& v);
  static bool validId(const String& id);

  // fuer Tests und die Ereignis-Funktion
  void event(uint8_t num, int type, const uint8_t* payload, size_t len);

private:
  enum Role : uint8_t { R_NONE, R_ADAPTER, R_UI };
  static const uint8_t MAXC = 8;   // >= WEBSOCKETS_SERVER_CLIENT_MAX der Bibliothek
  Role roles[MAXC] = {};
  bool started = false;
  uint16_t wsPort = 81;
  String tok;
  std::map<String, String> vals;   // nur Datenpunkte aus der ID-Liste
  std::vector<String> ids;
  uint32_t idsHash = 0;
  uint32_t tIds = 0, tSig = 0, tPoke = 0;
  bool pokePending = false;
  String lastSig;
  uint32_t lastAdapterT = 0;
  uint32_t rxCount = 0, setCount = 0;
  String lastSet;
  void handle(uint8_t num, const char* p, size_t len);
  void sendInfo(uint8_t num);
  void sendTo(Role r, const String& s);
  void refreshIds(bool force);
  bool wanted(const String& id) const;
  void store(const String& id, const String& val);
};

extern Iob iob;
