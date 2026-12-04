// History.cpp - Verlauf fuer die Diagramme (siehe History.h)
#include "History.h"
#include "config.h"
#include "Web.h"            // g_loopLoad
#include <WiFi.h>
#include <time.h>

History hist;

static const uint32_t SAMPLE_MS = 2000;     // so oft wird g_loopLoad neu berechnet
static const uint32_t TEMP_MS = 10000;      // Chiptemperatur seltener lesen
static const uint32_t MINUTE_MS = 60000;

void History::loop(uint32_t now) {
  if (!started) {
    started = true;
    lastSample = minuteStart = lastTemp = now;
    lastPoint = now;
    return;
  }
  if (msSince(now, lastSample) >= SAMPLE_MS) {
    lastSample = now;
    loadSum += g_loopLoad;
    loadN++;
    if (msSince(now, lastTemp) >= TEMP_MS || !tempN) {
      lastTemp = now;
      float t = temperatureRead();
      if (t == t && t > -40 && t < 150) { tempSum += t; tempN++; }
    }
    if (WiFi.status() == WL_CONNECTED) { rssiSum += WiFi.RSSI(); rssiN++; }
    uint32_t h = ESP.getFreeHeap();
    if (h < heapMin) heapMin = h;
  }
  if (msSince(now, minuteStart) >= MINUTE_MS) {
    minuteStart += MINUTE_MS;
    if (msSince(now, minuteStart) >= MINUTE_MS) minuteStart = now;   // lange blockiert: nicht nachholen
    HistPt x;
    x.load2 = loadN ? (uint8_t)constrain(lroundf(loadSum / loadN * 2), 0, 200) : 255;
    x.temp10 = tempN ? (int16_t)lroundf(tempSum / tempN * 10) : INT16_MIN;
    x.rssi = rssiN ? (int8_t)constrain(rssiSum / rssiN, -120, -1) : 0;
    x.heapK = heapMin != 0xFFFFFFFF ? (uint16_t)min<uint32_t>(heapMin / 1024, 65535) : 0;
    addMinute(x);
    lastPoint = now;
    loadSum = 0; loadN = 0; tempSum = 0; tempN = 0; rssiSum = 0; rssiN = 0; heapMin = 0xFFFFFFFF;
  }
}

void History::addMinute(const HistPt& x) {
  minute.push(x);
  if (x.load2 != 255) { d_load += x.load2; d_loadN++; }
  if (x.temp10 != INT16_MIN) { d_temp += x.temp10; d_tempN++; }
  if (x.rssi) { d_rssi += x.rssi; d_rssiN++; }
  if (x.heapK && x.heapK < d_heap) d_heap = x.heapK;
  if (++d_n >= 5) {
    HistPt y;
    y.load2 = d_loadN ? (uint8_t)(d_load / d_loadN) : 255;
    y.temp10 = d_tempN ? (int16_t)(d_temp / d_tempN) : INT16_MIN;
    y.rssi = d_rssiN ? (int8_t)(d_rssi / d_rssiN) : 0;
    y.heapK = d_heap != 0xFFFF ? d_heap : 0;
    day.push(y);
    d_load = d_temp = d_rssi = 0; d_loadN = d_tempN = d_rssiN = d_n = 0; d_heap = 0xFFFF;
  }
}

void History::json(JsonObject o, bool dayRange, uint32_t now) const {
  o["step"] = dayRange ? 300 : 60;
  o["age_s"] = msSince(now, lastPoint) / 1000;            // seit dem juengsten Punkt
  time_t t = time(nullptr);
  if (t > 1700000000) o["now"] = (uint32_t)t;           // Uhr gestellt: echte Uhrzeiten an der Achse
  JsonArray l = o["load"].to<JsonArray>(), te = o["temp"].to<JsonArray>(),
            r = o["rssi"].to<JsonArray>(), h = o["heap"].to<JsonArray>();
  int n = dayRange ? day.count : minute.count;
  for (int i = 0; i < n; i++) {
    const HistPt& x = dayRange ? day.at(i) : minute.at(i);
    if (x.load2 == 255) l.add(nullptr); else l.add(x.load2 / 2.0f);
    if (x.temp10 == INT16_MIN) te.add(nullptr); else te.add(x.temp10 / 10.0f);
    if (!x.rssi) r.add(nullptr); else r.add(x.rssi);
    if (!x.heapK) h.add(nullptr); else h.add(x.heapK);
  }
}
