// Sensor.cpp - BME280/BMP280/BME680/BME688 (Formeln nach den Bosch-Datenblaettern) + Auswertung
#include "Sensor.h"
#include <Wire.h>
#include <Preferences.h>

const char* envChipName(uint8_t c) {
  switch (c) {
    case CHIP_BMP280: return "BMP280";
    case CHIP_BME280: return "BME280";
    case CHIP_BME680: return "BME680";
    case CHIP_BME688: return "BME688";
    default: return "";
  }
}

// ---------------------------------------------------------------- I2C
bool EnvSensor::rd(uint8_t reg, uint8_t* buf, int n) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(addr, (size_t)n) != (size_t)n) return false;
  for (int i = 0; i < n; i++) buf[i] = Wire.read();
  return true;
}

bool EnvSensor::wr(uint8_t reg, uint8_t v) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  Wire.write(v);
  return Wire.endTransmission() == 0;
}

void EnvSensor::begin(uint8_t sda, uint8_t scl) {
  started = Wire.begin(sda, scl);
  Wire.setClock(100000);
  if (started) probe();
}

bool EnvSensor::probe() {
  tProbe = millis();
  chipT = CHIP_NONE;
  const uint8_t addrs[] = {0x76, 0x77};
  for (uint8_t a : addrs) {
    addr = a;
    uint8_t id = 0;
    if (!rd(0xD0, &id, 1)) continue;
    if (id == 0x60) chipT = CHIP_BME280;
    else if (id == 0x58 || id == 0x56 || id == 0x57) chipT = CHIP_BMP280;
    else if (id == 0x61) {
      uint8_t var = 0;
      rd(0xF0, &var, 1);
      chipT = var == 1 ? CHIP_BME688 : CHIP_BME680;
    } else continue;
    if (!readCalib()) { chipT = CHIP_NONE; continue; }
    Serial.printf("[sens] %s an 0x%02X\n", envChipName(chipT), addr);
    errors = 0;
    return true;
  }
  addr = 0;
  return false;
}

static inline uint16_t u16le(const uint8_t* b) { return b[0] | (b[1] << 8); }
static inline int16_t s16le(const uint8_t* b) { return (int16_t)(b[0] | (b[1] << 8)); }

bool EnvSensor::readCalib() {
  if (chipT == CHIP_BME280 || chipT == CHIP_BMP280) {
    uint8_t c[26];
    if (!rd(0x88, c, 26)) return false;
    T1 = u16le(c); T2 = s16le(c + 2); T3 = s16le(c + 4);
    P1 = u16le(c + 6); P2 = s16le(c + 8); P3 = s16le(c + 10); P4 = s16le(c + 12); P5 = s16le(c + 14);
    P6 = s16le(c + 16); P7 = s16le(c + 18); P8 = s16le(c + 20); P9 = s16le(c + 22);
    H1 = c[25];
    if (chipT == CHIP_BME280) {
      uint8_t e[7];
      if (!rd(0xE1, e, 7)) return false;
      H2 = s16le(e);
      H3 = e[2];
      H4 = (int16_t)(((int8_t)e[3]) * 16) | (e[4] & 0x0F);
      H5 = (int16_t)(((int8_t)e[5]) * 16) | (e[4] >> 4);
      H6 = (int8_t)e[6];
    }
    return true;
  }
  // BME680/688
  uint8_t a[23], b[14], c[5];
  if (!rd(0x8A, a, 23) || !rd(0xE1, b, 14) || !rd(0x00, c, 5)) return false;
  // a[i] = Register 0x8A+i, b[i] = 0xE1+i, c[i] = 0x00+i
  pt2 = s16le(a + 0);                 // 0x8A/0x8B
  pt3 = (int8_t)a[2];                 // 0x8C
  pp1 = u16le(a + 4);                 // 0x8E/0x8F
  pp2 = s16le(a + 6);                 // 0x90/0x91
  pp3 = (int8_t)a[8];                 // 0x92
  pp4 = s16le(a + 10);                // 0x94/0x95
  pp5 = s16le(a + 12);                // 0x96/0x97
  pp7 = (int8_t)a[14];                // 0x98
  pp6 = (int8_t)a[15];                // 0x99
  pp8 = s16le(a + 18);                // 0x9C/0x9D
  pp9 = s16le(a + 20);                // 0x9E/0x9F
  pp10 = a[22];                       // 0xA0
  ph2 = (uint16_t)((b[0] << 4) | (b[1] >> 4));     // 0xE1, 0xE2
  ph1 = (uint16_t)((b[2] << 4) | (b[1] & 0x0F));   // 0xE3, 0xE2
  ph3 = (int8_t)b[3];                 // 0xE4
  ph4 = (int8_t)b[4];
  ph5 = (int8_t)b[5];
  ph6 = b[6];                         // 0xE7
  ph7 = (int8_t)b[7];                 // 0xE8
  pt1 = u16le(b + 8);                 // 0xE9/0xEA
  pg2 = s16le(b + 10);                // 0xEB/0xEC
  pg1 = (int8_t)b[12];                // 0xED
  pg3 = (int8_t)b[13];                // 0xEE
  heatVal = (int8_t)c[0];             // 0x00
  heatRange = (c[2] & 0x30) >> 4;     // 0x02
  swErr = ((int8_t)(c[4] & 0xF0)) / 16;   // 0x04
  return true;
}

uint8_t EnvSensor::heaterRes(float target, float amb) const {
  float v1 = (pg1 / 16.0f) + 49.0f;
  float v2 = ((pg2 / 32768.0f) * 0.0005f) + 0.00235f;
  float v3 = pg3 / 1024.0f;
  float v4 = v1 * (1.0f + (v2 * target));
  float v5 = v4 + (v3 * amb);
  float r = 3.4f * ((v5 * (4.0f / (4.0f + heatRange)) * (1.0f / (1.0f + (heatVal * 0.002f)))) - 25);
  return r < 0 ? 0 : r > 255 ? 255 : (uint8_t)r;
}

bool EnvSensor::trigger() {
  if (chipT == CHIP_BME280 || chipT == CHIP_BMP280) {
    if (chipT == CHIP_BME280 && !wr(0xF2, 0x01)) return false;   // Feuchte x1 (vor ctrl_meas!)
    wr(0xF5, 0x00);                                              // kein Filter
    return wr(0xF4, (1 << 5) | (1 << 2) | 0x01);                // T x1, P x1, forced
  }
  // BME680/688: T x2, P x4, H x1, Heizung 320 Grad / 150 ms
  wr(0x72, 0x01);
  wr(0x75, 0x00);
  wr(0x5A, heaterRes(320, r.hasT ? r.t : 25));
  wr(0x64, 0x65);                                                // 150 ms: 37 * 4
  wr(0x71, chipT == CHIP_BME688 ? 0x20 : 0x10);                 // Gasmessung an (Profil 0)
  return wr(0x74, (2 << 5) | (3 << 2) | 0x01);
}

bool EnvSensor::readResult() {
  EnvReading n;
  n.chip = chipT;
  if (chipT == CHIP_BME280 || chipT == CHIP_BMP280) {
    uint8_t st = 0;
    if (!rd(0xF3, &st, 1) || (st & 0x08)) return false;          // misst noch
    uint8_t d[8];
    if (!rd(0xF7, d, chipT == CHIP_BME280 ? 8 : 6)) return false;
    int32_t aP = ((uint32_t)d[0] << 12) | ((uint32_t)d[1] << 4) | (d[2] >> 4);
    int32_t aT = ((uint32_t)d[3] << 12) | ((uint32_t)d[4] << 4) | (d[5] >> 4);
    if (aT == 0x80000) return false;                             // Messung uebersprungen
    double v1 = (aT / 16384.0 - T1 / 1024.0) * T2;
    double v2 = (aT / 131072.0 - T1 / 8192.0) * (aT / 131072.0 - T1 / 8192.0) * T3;
    double tf = v1 + v2;
    n.t = tf / 5120.0;
    n.hasT = true;
    v1 = tf / 2.0 - 64000.0;
    v2 = v1 * v1 * P6 / 32768.0;
    v2 = v2 + v1 * P5 * 2.0;
    v2 = v2 / 4.0 + P4 * 65536.0;
    v1 = (P3 * v1 * v1 / 524288.0 + P2 * v1) / 524288.0;
    v1 = (1.0 + v1 / 32768.0) * P1;
    if (v1 != 0) {
      double p = 1048576.0 - aP;
      p = (p - v2 / 4096.0) * 6250.0 / v1;
      v1 = P9 * p * p / 2147483648.0;
      v2 = p * P8 / 32768.0;
      p = p + (v1 + v2 + P7) / 16.0;
      n.p = p / 100.0;
      n.hasP = true;
    }
    if (chipT == CHIP_BME280) {
      int32_t aH = (d[6] << 8) | d[7];
      double h = tf - 76800.0;
      h = (aH - (H4 * 64.0 + H5 / 16384.0 * h)) *
          (H2 / 65536.0 * (1.0 + H6 / 67108864.0 * h * (1.0 + H3 / 67108864.0 * h)));
      h = h * (1.0 - H1 * h / 524288.0);
      n.h = h < 0 ? 0 : h > 100 ? 100 : h;
      n.hasH = true;
    }
  } else {
    uint8_t d[17];
    if (!rd(0x1D, d, 17)) return false;                           // 0x1D..0x2D
    if (!(d[0] & 0x80)) return false;                             // noch keine neuen Daten
    uint32_t aP = ((uint32_t)d[2] << 12) | ((uint32_t)d[3] << 4) | (d[4] >> 4);
    uint32_t aT = ((uint32_t)d[5] << 12) | ((uint32_t)d[6] << 4) | (d[7] >> 4);
    uint16_t aH = (d[8] << 8) | d[9];
    float v1 = ((aT / 16384.0f) - (pt1 / 1024.0f)) * pt2;
    float v2 = ((aT / 131072.0f) - (pt1 / 8192.0f)) * ((aT / 131072.0f) - (pt1 / 8192.0f)) * (pt3 * 16.0f);
    float tf = v1 + v2;
    n.t = tf / 5120.0f;
    n.hasT = true;
    v1 = (tf / 2.0f) - 64000.0f;
    v2 = v1 * v1 * (pp6 / 131072.0f);
    v2 = v2 + (v1 * pp5 * 2.0f);
    v2 = (v2 / 4.0f) + (pp4 * 65536.0f);
    v1 = (((pp3 * v1 * v1) / 16384.0f) + (pp2 * v1)) / 524288.0f;
    v1 = (1.0f + (v1 / 32768.0f)) * pp1;
    if (v1 != 0) {
      float p = 1048576.0f - aP;
      p = ((p - (v2 / 4096.0f)) * 6250.0f) / v1;
      v1 = (pp9 * p * p) / 2147483648.0f;
      v2 = p * (pp8 / 32768.0f);
      float v3 = (p / 256.0f) * (p / 256.0f) * (p / 256.0f) * (pp10 / 131072.0f);
      p = p + (v1 + v2 + v3 + (pp7 * 128.0f)) / 16.0f;
      n.p = p / 100.0f;
      n.hasP = true;
    }
    float tc = n.t;
    v1 = aH - ((ph1 * 16.0f) + ((ph3 / 2.0f) * tc));
    v2 = v1 * ((ph2 / 262144.0f) * (1.0f + ((ph4 / 16384.0f) * tc) + ((ph5 / 1048576.0f) * tc * tc)));
    float v3 = ph6 / 16384.0f, v4 = ph7 / 2097152.0f;
    float h = v2 + ((v3 + (v4 * tc)) * v2 * v2);
    n.h = h < 0 ? 0 : h > 100 ? 100 : h;
    n.hasH = true;
    // Gas: BME680 in 0x2A/0x2B, BME688 in 0x2C/0x2D
    const uint8_t* g = chipT == CHIP_BME688 ? d + 15 : d + 13;
    uint16_t adc = (g[0] << 2) | (g[1] >> 6);
    uint8_t range = g[1] & 0x0F;
    bool valid = g[1] & 0x20, stable = g[1] & 0x10;
    if (valid && stable) {
      if (chipT == CHIP_BME688) {
        uint32_t a = 262144UL >> range;
        int32_t b = ((int32_t)adc - 512) * 3 + 4096;
        n.g = 1000000.0f * a / b;
      } else {
        static const float k1[16] = {0, 0, 0, 0, 0, -1, 0, -0.8f, 0, 0, -0.2f, -0.5f, 0, -1, 0, 0};
        static const float k2[16] = {0, 0, 0, 0, 0.1f, 0.7f, 0, -0.8f, -0.1f, 0, 0, 0, 0, 0, 0, 0};
        float a = (1340.0f + (5.0f * swErr)) * (1.0f + k1[range] / 100.0f);
        float b = 1.0f + (k2[range] / 100.0f);
        n.g = 1.0f / (b * 0.000000125f * (float)(1UL << range) * (((adc - 512.0f) / a) + 1.0f));
      }
      n.hasG = n.g > 0;
    }
  }
  r = n;
  return true;
}

void EnvSensor::loop(uint32_t now) {
  if (!started) return;
  if (chipT == CHIP_NONE) {                                      // nachstecken erlaubt
    if (now - tProbe > 30000) probe();
    return;
  }
  if (!measuring) {
    if (tRead && now - tStart < PERIOD_MS) return;
    tStart = now;
    if (trigger()) measuring = true;
    else if (++errors > 3) chipT = CHIP_NONE;
    return;
  }
  uint32_t wait = (chipT == CHIP_BME680 || chipT == CHIP_BME688) ? 250 : 20;
  if (now - tStart < wait) return;
  if (readResult()) {
    measuring = false;
    tRead = now;
    isFresh = true;
    errors = 0;
  } else if (now - tStart > 1000) {                              // haengt -> neu versuchen
    measuring = false;
    if (++errors > 3) {
      Serial.println("[sens] Sensor antwortet nicht mehr");
      chipT = CHIP_NONE;
    }
  }
}

bool EnvSensor::fresh() {
  bool f = isFresh;
  isFresh = false;
  return f;
}

static void readingJson(JsonObject o, const EnvReading& r) {
  o["chip"] = envChipName(r.chip);
  if (r.hasT) o["temp"] = roundf(r.t * 10) / 10;
  if (r.hasH) o["hum"] = roundf(r.h);
  if (r.hasP) o["press"] = roundf(r.p * 10) / 10;
  if (r.hasG) o["gas"] = roundf(r.g / 100) / 10;      // kOhm
}

void EnvSensor::json(JsonObject o, uint32_t now) const {
  o["chip"] = chipT ? envChipName(chipT) : "";
  if (chipT) {
    char a[6];
    snprintf(a, sizeof a, "0x%02X", addr);
    o["addr"] = a;
  }
  if (tRead) {
    readingJson(o["values"].to<JsonObject>(), r);
    o["age"] = (now - tRead) / 1000;
  }
}

// ---------------------------------------------------------------- Auswertung (Master)
void Rack::load() {
  Preferences p;
  if (!p.begin("sens", true)) return;
  alarmOn = p.getUChar("alarm", 1);
  drop = constrain((int)p.getUChar("drop", 40), 10, 90);
  p.end();
}

void Rack::save() {
  Preferences p;
  p.begin("sens", false);
  p.putUChar("alarm", alarmOn);
  p.putUChar("drop", drop);
  p.end();
}

void Rack::reset() {
  for (auto& d : devs) {
    d.base = 0;
    d.gasSince = 0;
    d.below = d.above = 0;
    d.alarm = false;
  }
  checkAlarm();
}

void Rack::input(const String& serial, const EnvReading& r, uint32_t now) {
  RackDev* d = nullptr;
  for (auto& x : devs) if (x.serial == serial) d = &x;
  if (!d) {
    if (devs.size() >= 8) return;
    devs.push_back(RackDev());
    d = &devs.back();
    d->serial = serial;
  }
  d->r = r;
  d->t = now;
  String name = nameOf ? nameOf(serial) : serial;
  if (onValue) {
    if (r.hasT) onValue(serial + "_temp", String(r.t, 1), name + " – Temperatur °C");
    if (r.hasH) onValue(serial + "_hum", String(r.h, 0), name + " – Feuchte %");
    if (r.hasP) onValue(serial + "_press", String(r.p, 1), name + " – Luftdruck hPa");
    if (r.hasG) onValue(serial + "_gas", String(r.g / 1000.0f, 1), name + " – Gas kΩ");
  }
  // Geruch: Gaswiderstand faellt schnell und deutlich unter den gelernten Normalwert
  if (r.hasG) {
    if (!d->gasSince) d->gasSince = now;
    if (d->base <= 0) d->base = r.g;
    bool warm = now - d->gasSince >= WARMUP_MS;
    float limit = d->base * (1.0f - drop / 100.0f);
    float clear = d->base * (1.0f - drop / 200.0f);
    if (!d->alarm) {
      // Normalwert: steigt schnell mit (sauberere Luft), faellt nur langsam (Drift, Feuchte)
      d->base += (r.g - d->base) * (r.g > d->base ? 0.1f : 0.002f);
      d->below = warm && r.g < limit ? d->below + 1 : 0;
      if (d->below >= 2 && alarmOn) {
        d->alarm = true;
        d->above = 0;
        Serial.printf("[sens] Geruchsalarm %s: %.0f Ohm (Normal %.0f)\n", serial.c_str(), r.g, d->base);
      }
    } else {
      d->above = r.g > clear ? d->above + 1 : 0;
      if (d->above >= 3 || !alarmOn) {
        d->alarm = false;
        d->below = 0;
      }
    }
  }
  if (onPublish) {
    JsonDocument doc;
    JsonObject o = doc.to<JsonObject>();
    readingJson(o, r);
    o["name"] = name;
    if (r.hasG) o["alarm"] = d->alarm;
    String s;
    serializeJson(doc, s);
    onPublish(serial, s);
  }
  checkAlarm();
}

void Rack::checkAlarm() {
  String names;
  for (auto& d : devs)
    if (d.alarm) {
      if (names.length()) names += ", ";
      names += nameOf ? nameOf(d.serial) : d.serial;
    }
  String t = names.length() ? "Geruch im Rack: " + names + "!" : String("");
  if (t != alarmText) {
    alarmText = t;
    if (onAlarm) onAlarm(t);
  }
}

void Rack::json(JsonObject o, uint32_t now) {
  o["alarm_on"] = alarmOn;
  o["drop"] = drop;
  o["alarm"] = alarmText;
  JsonArray a = o["devices"].to<JsonArray>();
  for (auto& d : devs) {
    JsonObject x = a.add<JsonObject>();
    x["serial"] = d.serial;
    x["name"] = nameOf ? nameOf(d.serial) : d.serial;
    readingJson(x, d.r);
    x["age"] = (now - d.t) / 1000;
    if (d.r.hasG) {
      x["base"] = roundf(d.base / 100) / 10;
      x["warm"] = now - d.gasSince >= WARMUP_MS;
      if (!x["warm"].as<bool>()) x["warm_s"] = (WARMUP_MS - (now - d.gasSince)) / 1000;
      x["alarm"] = d.alarm;
    }
  }
}
