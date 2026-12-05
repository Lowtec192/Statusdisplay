// Weather.h - Wetter von Open-Meteo (kostenlos, ohne Konto/Schluessel)
//
// Alle <interval> Minuten GET http://api.open-meteo.com/v1/forecast?latitude=..&longitude=..&current=..&daily=..
// (ohne TLS, die Antwort ist ~1 kB). Daraus werden Messwerte "wx_*", die wie openSenseMap/Klipper als
// Quelle eines Dienstes dienen:
//   wx_jetzt  {"t":"3° bewölkt","i":"cloud"}   wx_heute {"t":"-1..4° 40%","i":"rain"}
//   wx_temp, wx_gefuehlt, wx_feuchte, wx_wind, wx_boeen, wx_lage (Text+Icon),
//   wx_max, wx_min, wx_regen (Wahrscheinlichkeit %), wx_regen_mm, wx_sonnenaufgang, wx_sonnenuntergang
// Der Ort wird in der Web-UI per Namenssuche (Open-Meteo-Geocoding, macht der Browser) oder als
// Koordinaten eingetragen. Konfiguration (POST /api/weather), im Flash unter "wx":
//   {"enabled":true,"lat":50.83,"lon":12.92,"place":"Chemnitz","interval":15} | {"action":"refresh"}
#pragma once
#include <Arduino.h>
#include <functional>
#include "Json.h"
#include "Fetch.h"

struct WxData {
  bool ok = false;
  float temp = NAN, feels = NAN, hum = NAN, wind = NAN, gust = NAN;
  int code = -1;                 // WMO-Wettercode jetzt
  bool day = true;
  int dayCode = -1;              // WMO-Wettercode heute
  float tmax = NAN, tmin = NAN, rainSum = NAN;
  int rainProb = -1;
  String sunrise, sunset;        // "07:58"
};

class Weather {
public:
  // Einstellungen
  bool on = false;
  float lat = NAN, lon = NAN;
  String place;
  int interval = 15;             // Minuten

  std::function<void(const String& key, const String& val, const String& label)> onValue;
  std::function<void()> onPlaceChange;   // anderer Ort -> alte wx_-Werte duerfen weg

  void begin();
  void loop(uint32_t now, bool allowStart);
  String configure(JsonVariantConst d);   // Fehlertext, leer = ok
  void stateJson(JsonObject o, uint32_t now) const;
  void statusJson(JsonObject o) const;    // kurz fuer /api/status (ioBroker)
  bool fetching() const { return bg.busy(); }
  bool enabled() const { return on && lat == lat && lon == lon; }
  const WxData& data() const { return cur; }

  // Hilfen (oeffentlich fuer Tests)
  static String url(float lat, float lon);
  static String parse(const String& body, WxData& w);   // Fehlertext
  static const char* codeText(int code);
  static const char* codeIcon(int code, bool day);

private:
  WxData cur;
  String error;
  uint32_t fetchedAt = 0;
  bool fetched = false, force = true;
  BgFetch bg;
  String taskBody;
  uint32_t generation = 0, taskGeneration = 0;
  void load();
  void save();
  void publish();
};

extern Weather wx;
