// Weather.cpp - siehe Weather.h
#include "Weather.h"
#include <Preferences.h>
#include <WiFi.h>

static const size_t WX_MAX_BODY = 8 * 1024;

void Weather::begin() { load(); }

void Weather::load() {
  Preferences p;
  if (!p.begin("wx", true)) return;
  on = p.getBool("on", false);
  String la = p.getString("lat", ""), lo = p.getString("lon", "");
  lat = la.length() ? la.toFloat() : NAN;
  lon = lo.length() ? lo.toFloat() : NAN;
  place = p.getString("place", "");
  interval = constrain((int)p.getUShort("int", 15), 10, 120);
  p.end();
}

void Weather::save() {
  Preferences p;
  p.begin("wx", false);
  p.putBool("on", on);
  p.putString("lat", lat == lat ? String(lat, 4) : String(""));
  p.putString("lon", lon == lon ? String(lon, 4) : String(""));
  p.putString("place", place);
  p.putUShort("int", interval);
  p.end();
}

// ------------------------------------------------------------------ Hilfen
String Weather::url(float la, float lo) {
  return "http://api.open-meteo.com/v1/forecast?latitude=" + String(la, 4) + "&longitude=" + String(lo, 4) +
         "&current=temperature_2m,apparent_temperature,relative_humidity_2m,weather_code,wind_speed_10m,wind_gusts_10m,is_day"
         "&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max,precipitation_sum,sunrise,sunset"
         "&timezone=auto&forecast_days=1";
}

// WMO-Wettercodes (Open-Meteo-Doku)
const char* Weather::codeText(int c) {
  switch (c) {
    case 0: return "klar";
    case 1: return "heiter";
    case 2: return "wolkig";
    case 3: return "bedeckt";
    case 45: case 48: return "Nebel";
    case 51: case 53: case 55: return "Niesel";
    case 56: case 57: return "Eisniesel";
    case 61: return "leichter Regen";
    case 63: return "Regen";
    case 65: return "starker Regen";
    case 66: case 67: return "Eisregen";
    case 71: return "leichter Schnee";
    case 73: return "Schnee";
    case 75: return "starker Schnee";
    case 77: return "Schneegriesel";
    case 80: case 81: return "Schauer";
    case 82: return "starke Schauer";
    case 85: case 86: return "Schneeschauer";
    case 95: return "Gewitter";
    case 96: case 99: return "Gewitter, Hagel";
    default: return "?";
  }
}

const char* Weather::codeIcon(int c, bool day) {
  if (c == 0 || c == 1) return day ? "sun" : "moon";
  if (c == 2) return day ? "cloudsun" : "cloud";
  if (c == 3) return "cloud";
  if (c == 45 || c == 48) return "fog";
  if ((c >= 71 && c <= 77) || c == 85 || c == 86) return "snow";
  if (c >= 95) return "storm";
  if (c >= 51 && c <= 82) return "rain";
  return "unknown";
}

static float num(JsonVariantConst v) { return v.is<float>() ? v.as<float>() : NAN; }
static float first(JsonVariantConst a) { return a.is<JsonArrayConst>() ? num(a[0]) : NAN; }
static String hhmm(JsonVariantConst a) {             // "2026-12-05T07:58" -> "07:58"
  const char* s = a.is<JsonArrayConst>() ? (const char*)(a[0] | "") : "";
  const char* t = strchr(s, 'T');
  return t && strlen(t) >= 6 ? String(t + 1).substring(0, 5) : String("");
}

String Weather::parse(const String& body, WxData& w) {
  JsonDocument doc;
  String head = body.substring(0, 8);
  head.trim();
  if (!head.startsWith("{") || deserializeJson(doc, body) != DeserializationError::Ok) return "Antwort ist kein JSON";
  if (doc["error"] | false) return String("Open-Meteo: ") + (doc["reason"] | "Fehler");
  JsonObjectConst c = doc["current"];
  if (c.isNull()) return "keine aktuellen Werte in der Antwort";
  w = WxData();
  w.temp = num(c["temperature_2m"]);
  w.feels = num(c["apparent_temperature"]);
  w.hum = num(c["relative_humidity_2m"]);
  w.wind = num(c["wind_speed_10m"]);
  w.gust = num(c["wind_gusts_10m"]);
  w.code = c["weather_code"] | -1;
  w.day = (c["is_day"] | 1) != 0;
  JsonObjectConst d = doc["daily"];
  if (!d.isNull()) {
    w.dayCode = d["weather_code"][0] | -1;
    w.tmax = first(d["temperature_2m_max"]);
    w.tmin = first(d["temperature_2m_min"]);
    w.rainSum = first(d["precipitation_sum"]);
    float rp = first(d["precipitation_probability_max"]);
    w.rainProb = rp == rp ? (int)lroundf(rp) : -1;
    w.sunrise = hhmm(d["sunrise"]);
    w.sunset = hhmm(d["sunset"]);
  }
  if (w.temp != w.temp) return "keine Temperatur in der Antwort";
  w.ok = true;
  return "";
}

// ------------------------------------------------------------------ Ablauf
void Weather::loop(uint32_t now, bool allowStart) {
  String err;
  if (bg.poll(err)) {
    bool current = taskGeneration == generation;
    WxData w;
    if (!err.length()) err = parse(taskBody, w);
    taskBody = "";
    if (current) {
      fetched = true;
      fetchedAt = now;
      error = err;
      if (!err.length()) {
        cur = w;
        publish();
        Serial.printf("[wx] %s: %.1f °C, %s\n", place.c_str(), cur.temp, codeText(cur.code));
      } else {
        Serial.printf("[wx] Fehler: %s\n", err.c_str());
      }
    }
  }
  if (!enabled() || bg.busy() || !allowStart || WiFi.status() != WL_CONNECTED) return;
  uint32_t iv = (uint32_t)interval * 60000UL;
  if (error.length()) iv = min<uint32_t>(iv, 5 * 60000UL);   // nach Fehler spaetestens in 5 min
  if (!force && fetched && now - fetchedAt < iv) return;
  if (!force && !fetched && fetchedAt && now - fetchedAt < 60000UL) return;
  force = false;
  fetchedAt = now;
  taskGeneration = generation;
  String u = url(lat, lon);
  bg.start("wx", [this, u]() { return httpGetBody(u, taskBody, WX_MAX_BODY); });
}

static String fmt(float v, int dec) { return v == v ? String(v, dec) : String(""); }
static String deg(float v) { return v == v ? String((int)lroundf(v)) + "°" : String("?"); }

void Weather::publish() {
  if (!onValue) return;
  const WxData& w = cur;
  String p = place.length() ? place : String("Wetter");
  auto put = [&](const char* k, const String& v, const String& what) {
    if (v.length()) onValue(k, v, p + " – " + what);
  };
  auto txt = [](const String& t, const char* icon) {
    JsonDocument d;
    d["t"] = t;
    d["i"] = icon;
    String s;
    serializeJson(d, s);
    return s;
  };
  put("wx_temp", fmt(w.temp, 1), "Temperatur °C");
  put("wx_gefuehlt", fmt(w.feels, 1), "gefühlt °C");
  put("wx_feuchte", fmt(w.hum, 0), "Luftfeuchte %");
  put("wx_wind", fmt(w.wind, 0), "Wind km/h");
  put("wx_boeen", fmt(w.gust, 0), "Böen km/h");
  put("wx_lage", txt(codeText(w.code), codeIcon(w.code, w.day)), "Wetterlage (Text + Icon)");
  put("wx_jetzt", txt(deg(w.temp) + " " + codeText(w.code), codeIcon(w.code, w.day)), "jetzt (Temperatur + Lage, Icon)");
  if (w.tmax == w.tmax) {
    put("wx_max", fmt(w.tmax, 1), "heute max. °C");
    put("wx_min", fmt(w.tmin, 1), "heute min. °C");
    String h = String(w.tmin == w.tmin ? String((int)lroundf(w.tmin)) : String("?")) + ".." + deg(w.tmax);
    if (w.rainProb >= 0) h += " " + String(w.rainProb) + "%";
    put("wx_heute", txt(h, codeIcon(w.dayCode >= 0 ? w.dayCode : w.code, true)), "heute (min..max, Regen %, Icon)");
  }
  if (w.rainProb >= 0) put("wx_regen", String(w.rainProb), "Regenwahrscheinlichkeit heute %");
  put("wx_regen_mm", fmt(w.rainSum, 1), "Niederschlag heute mm");
  put("wx_sonnenaufgang", w.sunrise, "Sonnenaufgang");
  put("wx_sonnenuntergang", w.sunset, "Sonnenuntergang");
}

// ------------------------------------------------------------------ Konfiguration
String Weather::configure(JsonVariantConst d) {
  if (d["action"].is<const char*>() && String((const char*)d["action"]) == "refresh") {
    if (!enabled()) return "erst einen Ort eintragen und einschalten";
    force = true;
    return "";
  }
  bool nOn = on;
  float nLat = lat, nLon = lon;
  String nPlace = place;
  int nInt = interval;
  if (!d["lat"].isNull() || !d["lon"].isNull()) {
    if (!d["lat"].is<float>() || !d["lon"].is<float>()) return "Koordinaten: lat und lon als Zahlen";
    nLat = d["lat"];
    nLon = d["lon"];
    if (nLat < -90 || nLat > 90 || nLon < -180 || nLon > 180) return "Koordinaten ausserhalb (-90..90 / -180..180)";
  }
  if (d["place"].is<const char*>()) {
    nPlace = (const char*)d["place"];
    nPlace.trim();
    if (nPlace.length() > 40) nPlace = nPlace.substring(0, 40);
  }
  if (d["enabled"].is<bool>()) nOn = d["enabled"];
  if (!d["interval"].isNull()) {
    nInt = d["interval"] | 0;
    if (nInt < 10 || nInt > 120) return "Abruf alle 10-120 Minuten";
  }
  if (nOn && (nLat != nLat || nLon != nLon)) return "erst einen Ort suchen oder Koordinaten eintragen";
  bool moved = nLat != lat || nLon != lon;
  bool switchedOn = nOn && !on;
  on = nOn; lat = nLat; lon = nLon; place = nPlace; interval = nInt;
  save();
  if (moved) {
    generation++;                                    // laufenden Abruf fuer den alten Ort verwerfen
    cur = WxData();
    fetched = false;
    error = "";
    if (onPlaceChange) onPlaceChange();
  }
  if (moved || switchedOn) force = true;
  Serial.printf("[wx] %s, %s (%.4f, %.4f), alle %d min\n", on ? "an" : "aus", place.c_str(), lat, lon, interval);
  return "";
}

void Weather::stateJson(JsonObject o, uint32_t now) const {
  o["enabled"] = on;
  if (lat == lat) { o["lat"] = lat; o["lon"] = lon; }
  o["place"] = place;
  o["interval"] = interval;
  o["busy"] = bg.busy();
  if (error.length()) o["error"] = error;
  if (fetched) o["fetched_ago"] = (now - fetchedAt) / 1000;
  if (cur.ok) statusJson(o["now"].to<JsonObject>());
}

void Weather::statusJson(JsonObject o) const {
  const WxData& w = cur;
  if (!w.ok) return;
  o["place"] = place;
  o["temp"] = roundf(w.temp * 10) / 10;
  if (w.feels == w.feels) o["feels"] = roundf(w.feels * 10) / 10;
  if (w.hum == w.hum) o["hum"] = (int)lroundf(w.hum);
  if (w.wind == w.wind) o["wind"] = roundf(w.wind * 10) / 10;
  if (w.gust == w.gust) o["gust"] = roundf(w.gust * 10) / 10;
  o["code"] = w.code;
  o["text"] = codeText(w.code);
  o["icon"] = codeIcon(w.code, w.day);
  if (w.tmax == w.tmax) o["max"] = roundf(w.tmax * 10) / 10;
  if (w.tmin == w.tmin) o["min"] = roundf(w.tmin * 10) / 10;
  if (w.rainProb >= 0) o["rain_prob"] = w.rainProb;
  if (w.rainSum == w.rainSum) o["rain_mm"] = roundf(w.rainSum * 10) / 10;
  if (w.dayCode >= 0) o["today_text"] = codeText(w.dayCode);
  if (w.sunrise.length()) o["sunrise"] = w.sunrise;
  if (w.sunset.length()) o["sunset"] = w.sunset;
}
