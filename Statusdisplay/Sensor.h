// Sensor.h - Umweltsensor am I2C (BME280 / BMP280 / BME680 / BME688, wird automatisch erkannt)
// und die Auswertung aller Sensoren im Verbund (Werte, MQTT, Geruchsalarm beim BME680).
//
// Jedes Geraet misst alle 10 s. Slaves schicken ihre Werte per Funk an den Master.
// Die Werte heissen <Seriennummer>_temp / _hum / _press / _gas und stehen wie die Feinstaub-Werte
// als "Quelle" fuer Dienste zur Verfuegung.
#pragma once
#include <Arduino.h>
#include "Json.h"
#include <functional>
#include <vector>

enum EnvChip : uint8_t { CHIP_NONE = 0, CHIP_BMP280 = 1, CHIP_BME280 = 2, CHIP_BME680 = 3, CHIP_BME688 = 4 };
const char* envChipName(uint8_t chip);

struct EnvReading {
  uint8_t chip = CHIP_NONE;
  bool hasT = false, hasH = false, hasP = false, hasG = false;
  float t = 0;               // Grad C
  float h = 0;               // % rel. Feuchte
  float p = 0;               // hPa
  float g = 0;               // Gaswiderstand in Ohm (nur BME680/688)
};

class EnvSensor {
public:
  static const uint32_t PERIOD_MS = 10000;
  void begin(uint8_t sda, uint8_t scl);
  void loop(uint32_t now);
  bool fresh();                      // neue Messung seit dem letzten Aufruf
  const EnvReading& last() const { return r; }
  uint8_t chip() const { return chipT; }
  uint8_t address() const { return addr; }
  uint32_t age(uint32_t now) const { return tRead ? now - tRead : 0xFFFFFFFF; }
  void json(JsonObject o, uint32_t now) const;

private:
  bool started = false;
  uint8_t addr = 0;
  uint8_t chipT = CHIP_NONE;
  EnvReading r;
  bool isFresh = false;
  uint32_t tStart = 0, tRead = 0, tProbe = 0;
  bool measuring = false;
  uint8_t errors = 0;
  // Kalibrierung BME280/BMP280
  uint16_t T1, P1;
  int16_t T2, T3, P2, P3, P4, P5, P6, P7, P8, P9;
  uint8_t H1, H3;
  int16_t H2, H4, H5;
  int8_t H6;
  // Kalibrierung BME680/688
  uint16_t pt1, pp1, ph1, ph2;
  int16_t pt2, pp2, pp4, pp5, pp8, pp9, pg2;
  int8_t pt3, pp3, pp6, pp7, ph3, ph4, ph5, ph7, pg1, pg3, heatVal, swErr;
  uint8_t pp10, ph6, heatRange;

  bool probe();
  bool readCalib();
  bool trigger();
  bool readResult();
  uint8_t heaterRes(float target, float amb) const;
  bool rd(uint8_t reg, uint8_t* buf, int n);
  bool wr(uint8_t reg, uint8_t v);
};

// Auswertung im Master (bzw. Einzelgeraet): alle Sensoren im Verbund
struct RackDev {
  String serial;
  EnvReading r;
  uint32_t t = 0;            // letzte Messung
  float base = 0;            // Gas: "saubere Luft" (gleitend)
  uint32_t gasSince = 0;     // erste gueltige Gasmessung (Einlaufzeit)
  uint8_t below = 0, above = 0;
  bool alarm = false;
};

class Rack {
public:
  bool alarmOn = true;               // Geruchsalarm (nur Geraete mit BME680/688)
  uint8_t drop = 40;                 // Alarm, wenn der Gaswiderstand um so viel % unter den Normalwert faellt
  static const uint32_t WARMUP_MS = 600000UL;   // 10 min Einlaufzeit nach dem Start
  std::vector<RackDev> devs;
  // Anbindung (setzt das Hauptprogramm)
  std::function<String(const String& serial)> nameOf;
  std::function<void(const String& key, const String& val, const String& label)> onValue;
  std::function<void(const String& serial, const String& json)> onPublish;
  std::function<void(const String& text)> onAlarm;   // leer = kein Alarm mehr

  void load();
  void save();
  void input(const String& serial, const EnvReading& r, uint32_t now);
  void json(JsonObject o, uint32_t now);
  void reset();                      // Normalwerte neu lernen

private:
  String alarmText;
  void checkAlarm();
};

extern EnvSensor env;               // im Hauptprogramm
extern Rack rack;
