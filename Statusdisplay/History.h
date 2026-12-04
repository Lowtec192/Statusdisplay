// History.h - Verlauf von CPU-Last, Temperatur, WLAN-Signal und freiem Speicher (nur im RAM)
//
// Zwei Ringe: 1 Punkt je Minute fuer die letzten 2 Stunden, 1 Punkt je 5 Minuten fuer 24 Stunden.
// Jeder Punkt ist der Mittelwert (Speicher: Minimum) seines Zeitraums. Nach einem Neustart beginnt
// der Verlauf von vorn. Die Web-UI zeichnet daraus die Diagramme unter Werte -> Verlauf (GET /api/history).
#pragma once
#include <Arduino.h>
#include "Json.h"

struct HistPt {
  uint8_t load2;      // Last in 0,5-%-Schritten (0..200), 255 = keine Daten
  int16_t temp10;     // Chiptemperatur in 0,1 °C, INT16_MIN = keine Daten
  int8_t rssi;        // dBm, 0 = nicht verbunden
  uint16_t heapK;     // freier Heap (Minimum) in kB
};

template <int N>
struct HistRing {
  HistPt p[N];
  int head = 0, count = 0;
  void push(const HistPt& x) { p[head] = x; head = (head + 1) % N; if (count < N) count++; }
  const HistPt& at(int i) const { return p[(head - count + i + N) % N]; }   // 0 = aeltester
};

class History {
public:
  static const int MIN_N = 120;     // 2 h zu je 1 min
  static const int DAY_N = 288;     // 24 h zu je 5 min
  // aus loop(): alle 2 s eine Probe, jede Minute ein Punkt
  void loop(uint32_t now);
  void json(JsonObject o, bool day, uint32_t now) const;
  // fuer Tests: einen Minutenpunkt direkt eintragen
  void addMinute(const HistPt& x);
private:
  HistRing<MIN_N> minute;
  HistRing<DAY_N> day;
  uint32_t lastSample = 0, minuteStart = 0, lastPoint = 0;
  bool started = false;
  // laufende Minute
  float loadSum = 0; int loadN = 0;
  float tempSum = 0; int tempN = 0;
  long rssiSum = 0; int rssiN = 0;
  uint32_t heapMin = 0xFFFFFFFF;
  uint32_t lastTemp = 0;
  // laufende 5 Minuten (aus den Minutenpunkten)
  long d_load = 0, d_temp = 0, d_rssi = 0; int d_loadN = 0, d_tempN = 0, d_rssiN = 0, d_n = 0;
  uint16_t d_heap = 0xFFFF;
};

extern History hist;
