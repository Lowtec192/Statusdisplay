// Hardware.h - Displaykette, Ausrichtung und Pins zur Laufzeit (Web-UI -> Flash).
// config.h liefert nur die Werkseinstellung. So passt eine Firmware fuer alle Geraete im Verbund.
#pragma once
#include <Arduino.h>
#include "Json.h"

struct Hardware {
  uint8_t modules;           // Anzahl 8x8-Matrizen (1..24)
  int rotate;                // 0 / 90 / 180 / 270
  bool mirror, reverse;
  uint8_t sck, mosi, cs;     // SPI zum MAX7219
  uint8_t sda, scl;          // I2C zum Sensor
  int8_t buzzer;             // Summer-Pin, -1 = keiner
  uint8_t volume;            // 1..3 (nur passiver Summer)
  uint8_t buzType;           // BUZ_PASSIVE / BUZ_ACTIVE_HIGH / BUZ_ACTIVE_LOW (Beeper.h)
  char led;                  // LED-Farbe der Module (r/g/b/y/w), nur fuer die Vorschau
  int8_t trim;               // Helligkeitsausgleich -8..+8 Stufen (Lichtausbeute je LED-Farbe)

  Hardware();
  void load();
  void save();
  void reset();                                  // Werkseinstellung aus config.h
  void toJson(JsonObject o) const;
  // Werte pruefen und uebernehmen; Fehlertext, leer = ok. needRestart: Module/Pins geaendert
  String fromJson(JsonVariantConst d, bool& needRestart);
};

extern Hardware hw;
// Weitere Pin-Nutzer ausserhalb von Hardware (Taster): Name oder nullptr; wird beim Speichern geprueft
extern const char* (*hwExtraPinUser)(int gpio);
// Wer nutzt diesen GPIO laut Hardware? ("MAX7219 CLK", "Summer", ...) oder nullptr
const char* hwPinUser(int gpio);
