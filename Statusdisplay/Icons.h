// Icons.h - 8x8-Icons als ASCII-Art (direkt in der Arduino IDE editierbar)
// '#' = LED an, '.' = aus. Breite = laengste Zeile ohne nachfolgende '.', Hoehe 8.
// Eigene Icons unten ergaenzen; der Name wird in SERVICES (config.h) benutzt.
#pragma once
#include <Arduino.h>
#include "Json.h"

struct IconDef { const char* name; const char* rows[8]; };

static const IconDef ICONS[] = {
  { "sun",     { "#..#..#.", ".#....#.", "...##...", "#.####.#", "..####..", "...##...", ".#....#.", "#..#..#." } },
  { "bolt",    { "...##...", "..##....", ".##.....", "######..", "...##...", "..##....", ".##.....", "##......" } },
  { "battery", { "..##....", ".####...", ".#..#...", ".####...", ".####...", ".####...", ".####...", "........" } },
  { "home",    { "...#....", "..###...", ".#####..", "#######.", ".#...#..", ".#.#.#..", ".#.#.#..", "........" } },
  { "thermo",  { "..#.....", ".#.#....", ".#.#....", ".###....", ".###....", "#####...", "#####...", ".###...." } },
  { "drop",    { "...#....", "...#....", "..###...", ".#####..", ".####...", ".#####..", "..###...", "........" } },
  { "wifi",    { "........", ".#####..", "#.....#.", "..###...", ".#...#..", "...#....", "...#....", "........" } },
  { "server",  { "######..", "#....#..", "######..", "........", "######..", "#....#..", "######..", "........" } },
  { "cpu",     { ".#.#.#..", "#######.", ".#...#..", "##.#.##.", ".#...#..", "#######.", ".#.#.#..", "........" } },
  { "plug",    { ".#.#....", ".#.#....", "#####...", "#####...", ".###....", "..#.....", "..#.....", "........" } },
  { "flame",   { "..#.....", "..##....", ".###.#..", ".#####..", "##.###..", "#...##..", ".#.##...", "..##...." } },
  { "mail",    { "........", "#######.", "##...##.", "#.#.#.#.", "#..#..#.", "#.....#.", "#######.", "........" } },
  { "car",     { "........", "..###...", ".#...#..", "#######.", "#######.", ".#...#..", "........", "........" } },
  { "door",    { "#####...", "#...#...", "#...#...", "#..##...", "#...#...", "#...#...", "#####...", "........" } },
  { "check",   { "........", "......#.", ".....##.", "#...##..", "##.##...", ".###....", "..#.....", "........" } },
  { "cross",   { "........", "#.....#.", ".#...#..", "..#.#...", "...#....", "..#.#...", ".#...#..", "#.....#." } },
  { "warn",    { "...#....", "..#.#...", "..#.#...", ".#.#.#..", ".#.#.#..", "#.....#.", "#######.", "........" } },
  { "unknown", { ".###....", "#...#...", "....#...", "...#....", "..#.....", "........", "..#.....", "........" } },
};
static const int ICON_COUNT = sizeof(ICONS) / sizeof(ICONS[0]);

// ------------------------------------------------------------------------------------------
// Icon-Speicher: eingebaute Icons (oben) + eigene Icons aus der Web-UI (Flash/NVS, je 8 Byte).
// Eigene Icons haben Vorrang: gleicher Name wie ein eingebautes = eingebautes ueberschrieben.
// Bitmap: 8 Zeilenbytes, Bit 7 (0x80) = linke Spalte. Breite = rechteste gesetzte Spalte + 1.
namespace icons {
  static const int MAX_CUSTOM = 32;
  void load();
  bool get(const char* name, uint8_t out[8]);       // false, wenn unbekannt
  int width(const uint8_t r[8]);
  String save(const String& name, const uint8_t r[8]); // Fehlertext, leer = ok
  bool remove(const String& name);                  // eigenes Icon loeschen (eingebautes kommt zurueck)
  void listJson(JsonObject o);                      // {"name":["#..#....",...]} - alle, eigene haben Vorrang
  void infoJson(JsonObject o);                      // {"custom":[...],"builtin":[...],"max":32}
  bool parseRows(JsonArrayConst rows, uint8_t out[8]);
}
