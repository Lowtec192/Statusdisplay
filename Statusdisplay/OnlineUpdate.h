// OnlineUpdate.h - Firmware-Update direkt von den GitHub-Releases
//
// Jedes Release (angelegt von der CI, siehe README "Releases") enthaelt release.json:
//   {"version":"3.23","files":{"c6":{"file":"statusdisplay-3.23-xiao-c6.bin","size":...,"sha256":"..."},"s3":{...}}}
// Pruefen:      GET https://github.com/<FW_REPO>/releases/latest/download/release.json (Hintergrund-Task)
//               - von Hand ("Jetzt pruefen") und, wenn eingeschaltet, einmal am Tag.
// Installieren: release.json der gewuenschten Version holen, die Datei fuer den eigenen Chip (BOARD_REL)
//               laden, dabei SHA-256 rechnen und mit release.json vergleichen, erst dann aktivieren.
// HTTPS mit echter Zertifikatspruefung (GithubCerts.h), deshalb erst mit gestellter Uhr (NTP).
// Im Verbund holt sich jeder Slave seine eigene Datei (Link: T_UPDNET), auch bei anderem Chip als der Master.
#pragma once
#include <Arduino.h>
#include "Json.h"
#include "config.h"

class Display;

// Fehlercodes von install() - dieselben meldet ein Slave im Beacon (Link::updErrText)
enum : uint8_t {
  OUPD_NET = 10,        // GitHub nicht erreichbar (Internet, DNS, Zertifikat)
  OUPD_NO_RELEASE = 11, // kein Release fuer diese Version
  OUPD_NO_FILE = 12,    // im Release keine Datei fuer diesen Chip
  OUPD_SHA = 13,        // Pruefsumme passt nicht
  OUPD_TIME = 14,       // Uhr noch nicht gestellt (fuer die Zertifikatspruefung noetig)
  OUPD_BUSY = 15,       // anderer Abruf laeuft / kein Speicher
};

struct ReleaseInfo {
  String version;
  String file;          // Datei fuer den eigenen Chip
  uint32_t size = 0;
  String sha256;        // 64 Hex-Zeichen, klein
};

class FwOnline {
public:
  bool daily = true;                    // einmal am Tag nach neuer Version schauen

  void load();
  void save();
  // aus loop(): Ergebnis des Pruef-Tasks uebernehmen, taeglich/auf Wunsch pruefen
  void loop(uint32_t now, bool allowStart);
  void checkNow() { force = true; }
  bool fetching() const { return busy; }
  bool newer() const { return latest.version.length() && cmpVer(latest.version, FW_VERSION) > 0; }
  const String& latestVersion() const { return latest.version; }
  String configure(JsonVariantConst d); // {"daily":bool}
  void stateJson(JsonObject o, uint32_t now);

  // Installation anfordern (Web-UI/REST); loop() im Sketch ruft dann install() auf
  void request(const String& version) { pendingVer = version; }
  String takeRequest() { String v = pendingVer; pendingVer = ""; return v; }
  // blockierend: laedt, prueft, schreibt; bei Erfolg Neustart (kehrt nicht zurueck). Rueckgabe: Fehlercode
  uint8_t install(Display& d, const String& version);
  uint8_t lastErr = 0;                  // letzter Fehler von install()
  String lastErrVer;

  // Hilfen (oeffentlich fuer Tests)
  static int cmpVer(const String& a, const String& b);      // "3.9" < "3.10" < "3.10.1"
  static String parse(const String& body, const char* board, ReleaseInfo& out);   // Fehlertext, leer = ok
  static String urlLatest();
  static String urlRelease(const String& version, const String& file);
  static const char* errText(uint8_t e);

private:
  ReleaseInfo latest;
  String error;                         // letzter Fehler beim Pruefen
  String pendingVer;
  uint32_t checkedAt = 0;               // millis() der letzten Pruefung
  bool checked = false, force = false;
  volatile bool busy = false, ready = false;
  String resBody, resErr;
  void* mutex = nullptr;
  void lock();
  void unlock();
  void start();
  static void taskFn(void* arg);
  void taskRun();                // die eigentliche Arbeit (siehe .cpp)
};

extern FwOnline fwOnline;

// HTTPS-GET (kleine Antwort, folgt Umleitungen, prueft das Zertifikat) - fuer Pruef-Task und install()
// Rueckgabe: HTTP-Status oder negativer Fehler; body bekommt hoechstens maxLen Byte
int githubGet(const String& url, String& body, size_t maxLen);
