// OpenSenseMap.cpp
#include "OpenSenseMap.h"
#include "Net.h"            // timeValid()
#include <Preferences.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <time.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

static const char* OSM_API = "https://api.opensensemap.org/boxes/";
static const size_t OSM_MAX_BODY = 48 * 1024;      // eine Box mit Beschreibung ist meist 2-10 kB

void Osm::begin() {
  mutex = xSemaphoreCreateMutex();
  load();
}

void Osm::lock() { xSemaphoreTake((SemaphoreHandle_t)mutex, portMAX_DELAY); }
void Osm::unlock() { xSemaphoreGive((SemaphoreHandle_t)mutex); }

void Osm::load() {
  Preferences p;
  if (!p.begin("osm", true)) return;
  on = p.getBool("on", false);
  box = p.getString("box", "");
  interval = constrain((int)p.getUShort("int", 5), 2, 120);
  maxAge = constrain((int)p.getUShort("age", 60), 0, 1440);
  p.end();
}

void Osm::save() {
  Preferences p;
  p.begin("osm", false);
  p.putBool("on", on);
  p.putString("box", box);
  p.putUShort("int", interval);
  p.putUShort("age", maxAge);
  p.end();
}

// ------------------------------------------------------------------ Hilfen
static bool isHex(char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }

String Osm::boxFromInput(const String& s) {
  // erste Folge aus genau 24 Hex-Zeichen (Link .../explore/<id>, .../boxes/<id>/sensors oder nur die ID)
  int run = 0;
  for (int i = 0; i <= (int)s.length(); i++) {
    if (i < (int)s.length() && isHex(s[i])) { run++; continue; }
    if (run == 24) { String id = s.substring(i - 24, i); id.toLowerCase(); return id; }
    run = 0;
  }
  return "";
}

String Osm::keyFor(const String& title) {
  String k = "osm_";
  bool us = true;                                   // kein _ am Anfang / doppelt
  for (int i = 0; i < (int)title.length() && k.length() < 28; i++) {
    unsigned char c = title[i];
    const char* rep = nullptr;
    if (c == 0xC3 && i + 1 < (int)title.length()) { // Umlaute (UTF-8)
      unsigned char d = title[i + 1];
      if (d == 0xA4 || d == 0x84) rep = "ae";
      else if (d == 0xB6 || d == 0x96) rep = "oe";
      else if (d == 0xBC || d == 0x9C) rep = "ue";
      else if (d == 0x9F) rep = "ss";
      if (rep) { k += rep; us = false; i++; continue; }
    }
    if (c >= 'A' && c <= 'Z') c = c - 'A' + 'a';
    if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) { k += (char)c; us = false; }
    else if (!us) { k += '_'; us = true; }
  }
  while (k.endsWith("_") && k.length() > 4) k = k.substring(0, k.length() - 1);
  if (k.length() == 4) k += "wert";
  return k;
}

static int64_t daysFromCivil(int y, unsigned m, unsigned d) {   // Howard Hinnant
  y -= m <= 2;
  const int era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = (unsigned)(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097LL + (int64_t)doe - 719468;
}

uint32_t Osm::parseIso(const char* s) {
  if (!s) return 0;
  int y, mo, d, h, mi, se;
  if (sscanf(s, "%4d-%2d-%2dT%2d:%2d:%2d", &y, &mo, &d, &h, &mi, &se) != 6) return 0;
  if (y < 2000 || mo < 1 || mo > 12 || d < 1 || d > 31 || h > 23 || mi > 59 || se > 60) return 0;
  return (uint32_t)(daysFromCivil(y, mo, d) * 86400LL + h * 3600 + mi * 60 + se);   // Zeitstempel sind UTC (Z)
}

String Osm::parse(const String& body, std::vector<OsmReading>& out, String& name, String& expo) {
  JsonDocument filter;
  filter["name"] = true;
  filter["exposure"] = true;
  filter["message"] = true;                         // Fehlermeldung der API
  JsonObject fs = filter["sensors"][0].to<JsonObject>();
  fs["title"] = true;
  fs["unit"] = true;
  fs["lastMeasurement"] = true;
  String head = body.substring(0, 16);
  head.trim();
  JsonDocument doc;
  if (!head.startsWith("{") ||                     // Wartungsseite o. ae. (der Filter wuerde sie still schlucken)
      deserializeJson(doc, body, DeserializationOption::Filter(filter)) != DeserializationError::Ok)
    return "Antwort ist kein JSON";
  if (!doc["sensors"].is<JsonArrayConst>()) {
    String m = doc["message"] | "";
    return m.length() ? "openSenseMap: " + m : String("keine Sensoren in der Antwort");
  }
  name = doc["name"] | "";
  expo = doc["exposure"] | "";
  out.clear();
  for (JsonObjectConst s : doc["sensors"].as<JsonArrayConst>()) {
    OsmReading r;
    r.title = s["title"] | "";
    r.title.trim();
    r.unit = s["unit"] | "";
    JsonVariantConst lm = s["lastMeasurement"];
    if (lm.is<JsonObjectConst>()) {
      JsonVariantConst v = lm["value"];
      r.value = v.is<const char*>() ? String((const char*)v) : (v.isNull() ? String("") : v.as<String>());
      r.value.trim();
      r.created = parseIso(lm["createdAt"] | "");
    }
    String k = keyFor(r.title);
    String key = k;
    for (int n = 2; ; n++) {                        // gleiche Titel (z. B. zwei "Temperatur") unterscheiden
      bool dup = false;
      for (auto& o : out) if (o.key == key) dup = true;
      if (!dup) break;
      key = k + "_" + String(n);
    }
    r.key = key;
    out.push_back(r);
  }
  return "";
}

// ------------------------------------------------------------------ Konfiguration
String Osm::configure(JsonVariantConst d) {
  if (d["action"].is<const char*>() && String((const char*)d["action"]) == "refresh") {
    if (!enabled()) return "erst eine Box eintragen und einschalten";
    force = true;
    return "";
  }
  bool nOn = on;
  String nBox = box;
  int nInt = interval, nAge = maxAge;
  if (d["box"].is<const char*>()) {
    String in = d["box"];
    in.trim();
    if (in.length()) {
      nBox = boxFromInput(in);
      if (!nBox.length()) return "keine Box-ID gefunden (24 Zeichen 0-9/a-f, steht im Link der Box)";
    } else {
      nBox = "";
    }
  }
  if (d["enabled"].is<bool>()) nOn = d["enabled"];
  if (d["interval"].is<int>()) {
    nInt = d["interval"];
    if (nInt < 2 || nInt > 120) return "Abruf alle 2-120 Minuten";
  }
  if (d["max_age"].is<int>()) {
    nAge = d["max_age"];
    if (nAge < 0 || nAge > 1440) return "max. Alter 0-1440 Minuten";
  }
  if (nOn && nBox.length() != 24) return "erst eine Box eintragen";
  bool boxChanged = nBox != box;
  bool switchedOn = nOn && !on;
  on = nOn; box = nBox; interval = nInt; maxAge = nAge;
  save();
  if (boxChanged) {
    lock();
    generation++;                                    // laufenden Abruf der alten Box verwerfen
    readings.clear();
    boxName = exposure = error = "";
    fetched = false;
    unlock();
    if (onBoxChange) onBoxChange();
  }
  if (boxChanged || switchedOn) force = true;
  Serial.printf("[osm] %s, Box %s, alle %d min, max. Alter %d min\n", on ? "an" : "aus",
                box.length() ? box.c_str() : "-", interval, maxAge);
  return "";
}

void Osm::stateJson(JsonObject o) {
  uint32_t now = millis();
  o["enabled"] = on;
  o["box"] = box;
  o["interval"] = interval;
  o["max_age"] = maxAge;
  o["busy"] = (bool)busy;
  lock();
  if (boxName.length()) o["name"] = boxName;
  if (exposure.length()) o["exposure"] = exposure;
  if (error.length()) o["error"] = error;
  if (fetched) o["fetched_ago"] = (now - lastFetch) / 1000;
  uint32_t epoch = timeValid() ? (uint32_t)time(nullptr) : 0;
  JsonArray a = o["sensors"].to<JsonArray>();
  for (auto& r : readings) {
    JsonObject s = a.add<JsonObject>();
    s["key"] = r.key;
    s["title"] = r.title;
    s["unit"] = r.unit;
    s["value"] = r.value;
    if (r.created && epoch >= r.created) s["age"] = epoch - r.created;
    if (r.old) s["old"] = true;
  }
  unlock();
}

// ------------------------------------------------------------------ Abruf
bool Osm::due() const {
  if (!enabled() || busy) return false;
  if (force) return true;
  uint32_t iv = (uint32_t)interval * 60000UL;
  if (error.length()) iv = min<uint32_t>(iv, 5 * 60000UL);   // nach Fehler spaetestens in 5 min
  return millis() - lastFetch > iv;
}

void Osm::loop(bool allowStart) {
  if (resultReady) {
    lock();
    String body = resBody, err = resErr;
    bool current = taskGeneration == generation;
    resBody = ""; resErr = "";
    resultReady = false;
    unlock();
    busy = false;
    if (current) apply(body, err);
  }
  if (allowStart && WiFi.status() == WL_CONNECTED && due()) startFetch();
}

void Osm::apply(const String& body, const String& err) {
  std::vector<OsmReading> rd;
  String name, expo, e = err;
  if (!e.length()) e = parse(body, rd, name, expo);
  uint32_t epoch = timeValid() ? (uint32_t)time(nullptr) : 0;
  std::vector<OsmReading> send;
  lock();
  lastFetch = millis();
  fetched = true;
  error = e;
  if (!e.length()) {
    for (auto& r : rd) {
      uint32_t age = (r.created && epoch >= r.created) ? epoch - r.created : 0;
      r.old = maxAge > 0 && r.created && epoch && age > (uint32_t)maxAge * 60;
      bool fresh = true;                             // nur neue Messungen weitergeben
      for (auto& o : readings)                       // schon gesendet (alt = nie gesendet)
        if (o.key == r.key && o.created == r.created && o.value == r.value && !o.old) fresh = false;
      if (r.value.length() && !r.old && fresh) send.push_back(r);
    }
    readings = rd;
    boxName = name;
    exposure = expo;
  }
  unlock();
  if (e.length()) {
    Serial.printf("[osm] Fehler: %s\n", e.c_str());
    return;
  }
  for (auto& r : send) {
    uint32_t age = (r.created && epoch >= r.created) ? epoch - r.created : 0;
    String label = "openSenseMap – " + r.title + (r.unit.length() ? " " + r.unit : String(""));
    if (onValue) onValue(r.key, r.value, label, age);
  }
  Serial.printf("[osm] %s: %u Sensoren, %u neue Werte\n", name.c_str(), (unsigned)rd.size(), (unsigned)send.size());
}

void Osm::startFetch() {
  busy = true;
  force = false;
  lastFetch = millis();
  taskBox = box;
  taskGeneration = generation;
  // TLS braucht ordentlich Stack
  if (xTaskCreate(taskFn, "osm", 12288, this, 1, nullptr) != pdPASS) {
    busy = false;
    lock();
    error = "kein Speicher fuer den Abruf";
    unlock();
  }
}

// Achtung: vTaskDelete(nullptr) kehrt nicht zurueck, lokale Objekte wuerden nie abgebaut (Speicherleck je Abruf).
// Deshalb steckt die Arbeit in taskRun(): beim Ruecksprung sind alle Strings/Clients freigegeben.
void Osm::taskFn(void* arg) {
  ((Osm*)arg)->taskRun();
  vTaskDelete(nullptr);
}

void Osm::taskRun() {
  Osm* self = this;
  String body, err;
  {
    WiFiClientSecure client;
    client.setInsecure();                          // Zertifikat wird nicht geprueft (wie bei RSS)
    HTTPClient http;
    http.setTimeout(10000);
    http.setConnectTimeout(8000);
    http.useHTTP10(true);                          // kein chunked encoding
    http.setUserAgent("statusdisplay/1.0");
    String url = String(OSM_API) + self->taskBox;
    if (!http.begin(client, url)) {
      err = "URL ungueltig";
    } else {
      int code = http.GET();
      if (code == 404) err = "Box nicht gefunden (ID pruefen)";
      else if (code != 200) err = code < 0 ? HTTPClient::errorToString(code) : ("HTTP " + String(code));
      else {
        Stream* s = http.getStreamPtr();
        int total = http.getSize();                  // -1 = unbekannt
        uint32_t t0 = millis();
        char buf[256];
        while (millis() - t0 < 20000) {
          int a = s->available();
          if (a > 0) {
            int n = s->readBytes(buf, min(a, (int)sizeof(buf)));
            if (body.length() + n > OSM_MAX_BODY) { err = "Antwort zu gross"; break; }
            body.concat(buf, n);
            if (total > 0 && (int)body.length() >= total) break;
          } else if (!client.connected() || (total > 0 && (int)body.length() >= total)) {
            break;
          } else {
            delay(5);
          }
        }
        if (!err.length() && !body.length()) err = "leere Antwort";
      }
      http.end();
    }
  }
  self->lock();
  self->resBody = body;
  self->resErr = err;
  self->resultReady = true;
  self->unlock();
}
