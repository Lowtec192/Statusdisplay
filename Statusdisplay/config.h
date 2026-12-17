// config.h - alle Einstellungen des Status-Displays
#pragma once
#include <Arduino.h>

// ---------------------------------------------------------------- Hardware
// Board: Pin-Tabelle, Beschriftung und Standardbelegung stehen in Board.h. Das Profil waehlt sich
// selbst nach dem Board in der Arduino IDE (ESP32-C6 -> XIAO ESP32-C6, ESP32-S3 -> XIAO ESP32-S3).
// Nur fuer ein eigenes Profil hier festlegen, z.B.:  #define BOARD_XIAO_ESP32S3
#include "Board.h"
// Standard-Pins (GPIO-Nummern) - kommen vom Board, hier bei Bedarf fest eintragen.
// Im Betrieb in der Web-UI unter Einstellungen -> Hardware -> Pins aenderbar.
#define PIN_SCK   BOARD_SCK   // MAX7219 CLK   (XIAO D8; C6: GPIO19, S3: GPIO7)
#define PIN_MOSI  BOARD_MOSI  // MAX7219 DIN   (XIAO D10; C6: GPIO18, S3: GPIO9)
#define PIN_CS    BOARD_CS    // MAX7219 CS    (XIAO D3; C6: GPIO21, S3: GPIO4)
#define PIN_SDA   BOARD_SDA   // I2C fuer BME280/BMP280/BME680 (XIAO D4)
#define PIN_SCL   BOARD_SCL   // (XIAO D5)
#define PIN_BUZZER -1         // passiver Summer (Piezo), z.B. 2 = D2; -1 = keiner (auch in der Web-UI einstellbar)
#define BUZZER_VOL 2          // 1 leise, 2 mittel, 3 laut
#define LED_COLOR 'r'         // Farbe der LED-Module fuer die Web-Vorschau: r rot, g gruen, b blau, y gelb, w weiss
// Gueltige LED-Farbe? (sonst rot)
inline char ledColor(int c) { return (c == 'r' || c == 'g' || c == 'b' || c == 'y' || c == 'w') ? (char)c : 'r'; }
#define SPI_HZ    8000000

#define MODULES   12          // 3x 4-fach-Modul = 12 Matrizen = 96x8
#define ROTATE    0           // 0 / 90 / 180 / 270   (siehe TEST_DISPLAY)
#define MIRROR    false
#define REVERSE   false       // Modulreihenfolge umdrehen

// XIAO ESP32-C6: HF-Schalter (BOARD_RF_ENABLE = GPIO3) einschalten und Antenne waehlen (BOARD_RF_SELECT = GPIO14).
// Beim XIAO ESP32-S3 gibt es nur U.FL, dort wirken beide Einstellungen nicht.
// Noetig, wenn als Board "ESP32C6 Dev Module" gewaehlt ist (die XIAO-Boarddefinition macht es selbst).
#define XIAO_RF_SWITCH  1
#define EXT_ANTENNA     0         // 1 = externe Antenne (U.FL), 0 = Chipantenne

// Auf 1 setzen: statt der Anzeige laeuft nur das Ausrichtungs-Testbild
#define TEST_DISPLAY 0

// ---------------------------------------------------------------- Netz
// WLAN, Geraetename, Antenne und MQTT werden in der Web-UI (Zahnrad) eingestellt und im Flash
// gespeichert. Die Werte hier sind nur die WERKSEINSTELLUNG. Ohne WLAN oeffnet das Display nach 30 s
// den Hotspot "Statusdisplay-Setup-XXXX" (Passwort = WEB_PASS) -> http://192.168.4.1
#define WIFI_SSID  "DeinWLAN"
#define WIFI_PASS  "DeinPasswort"
#define HOSTNAME   "statusdisplay"

#define MQTT_HOST  "192.168.1.10"
#define MQTT_PORT  1883
#define MQTT_USER  ""            // leer = ohne Login
#define MQTT_PASS  ""
#define MQTT_BASE  "statusdisplay"

// Web-UI (http://statusdisplay.local oder IP) und Update ueber WLAN.
// Werkseinstellung - aendern kannst du das spaeter in der Web-UI (Einstellungen -> Zugang).
// WEB_PASS leer = ohne Login (nur im eigenen Netz vertretbar).
#define WEB_USER   "admin"
#define WEB_PASS   "statusdisplay"
#define OTA_PASS   "statusdisplay"   // Passwort fuer Upload aus der Arduino IDE (Netzwerk-Port)
// Zugang vergessen: BOOT-Taste am XIAO im Betrieb 5 s gedrueckt halten -> Login wieder wie oben.
// (Nicht beim Einschalten druecken, dann startet der Bootloader.)  -1 = aus
#define PIN_BOOT   BOARD_BOOT
// Speicherwaechter: Neustart, wenn eine Minute lang weniger frei ist bzw. der groesste Block kleiner ist
#define MEM_GUARD_FREE  (24 * 1024)
#define MEM_GUARD_BLOCK (10 * 1024)
#define FW_VERSION "3.35"   // bei jeder Auslieferung hochzaehlen; dazu kommt automatisch eine Build-Kennung
#define IOB_WS_PORT   81         // WebSocket fuer den ioBroker-Adapter (esp32-4848s040 ab 0.4.0) und die Datenpunkt-Auswahl

// Online-Update: GitHub-Repo mit den Releases (release.json + .bin je Board). "" = Online-Update aus.
#define FW_REPO "Lowtec192/Statusdisplay"

// Vergangene ms seit t. Liegt t "nach" now (t gerade frisch mit millis() gesetzt, now schon am Anfang
// von loop() geholt), ist das 0 statt eines riesigen Werts durch den Unterlauf.
inline uint32_t msSince(uint32_t now, uint32_t t) { return (int32_t)(now - t) > 0 ? now - t : 0; }

#define NTP_HOST   "pool.ntp.org"
#define TIMEZONE   "CET-1CEST,M3.5.0,M10.5.0/3"   // MEZ/MESZ inkl. Umstellung

// ---------------------------------------------------------------- Anzeige
#define BRIGHT_DAY    4          // 0..15
#define BRIGHT_NIGHT  0
#define NIGHT_FROM    22         // Stunde (lokal), ab der BRIGHT_NIGHT gilt
#define NIGHT_TO      6

#define MODE          "auto"     // auto / clock / overview / news / off
#define CLOCK_SEC     10
#define OVERVIEW_SEC  15

#define SCROLL_MS     30         // ms pro Pixel beim Lauftext
#define SCROLL_MIN    10         // einstellbares Tempo: 10..120 ms pro Pixel (kleiner = schneller)
#define SCROLL_MAX    120
#define FRAME_MAX_MS  40         // ohne Bewegung spaetestens so oft neu zeichnen (Uhr, neue Inhalte)
#define TEXT_REPEAT   1
#define TEXT_QUEUE    10

#define WDT_SEC       0          // Watchdog in s, 0 = aus

// ---------------------------------------------------------------- Dienste
// Die Dienste werden in der Web-UI bearbeitet und im Flash gespeichert.
// Diese Tabelle ist nur die WERKSEINSTELLUNG (beim allerersten Start und bei "Zuruecksetzen").
#define MAX_SERVICES 24           // insgesamt, verteilt auf bis zu MAX_PAGES Seiten
#define MAX_PAGES 6
#define MAX_PER_PAGE 8
// Jeder Dienst bekommt ein gleich breites Feld in der Uebersicht
// (4 Dienste -> je 24 px, 3 -> 32 px, 6 -> 16 px).
//   key     : Topic  <MQTT_BASE>/svc/<key>
//   icon    : Name aus Icons.h
//   type    : SVC_BAR   -> Balken aus Wert v zwischen min und max
//             SVC_TEXT  -> kurzer Text/Wert in Mini-Schrift (z.B. "21°", "3.2k")
//             SVC_STATE -> nur Zustand: ok / warn / err
//             SVC_GRAPH -> Mini-Verlauf der letzten <span> Minuten als Saeulen (nur RAM, ab 3.31)
//   timeout : Sekunden ohne Update -> Feld wird als "veraltet" markiert (0 = nie)
enum SvcType { SVC_BAR, SVC_TEXT, SVC_STATE, SVC_GRAPH };
inline const char* typeName(SvcType t) {
  return t == SVC_BAR ? "bar" : t == SVC_TEXT ? "text" : t == SVC_GRAPH ? "graph" : "state";
}
#define GRAPH_POINTS 96           // Messpunkte je Verlauf (= breitestes Feld)

struct ServiceDef {
  const char* key;
  const char* icon;
  SvcType type;
  float min;
  float max;
  uint32_t timeout;
};

static const ServiceDef SERVICES[] = {
  // key       icon       type        min  max     timeout
  { "pv",     "sun",     SVC_BAR,    0,   10000,  300 },
  { "akku",   "battery", SVC_BAR,    0,   100,    300 },
  { "temp",   "thermo",  SVC_TEXT,   0,   0,      900 },
  { "server", "server",  SVC_STATE,  0,   0,      300 },
};
static const int SERVICE_COUNT = sizeof(SERVICES) / sizeof(SERVICES[0]);
