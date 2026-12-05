// Klipper.cpp - Status von Klipper/Moonraker-Druckern (siehe Klipper.h)
#include "Klipper.h"
#include "config.h"
#include "Beeper.h"            // Fault
#include <Preferences.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

Klipper klip;

static const uint32_t EVERY_PRINTING_MS = 10000;
static const uint32_t EVERY_IDLE_MS = 30000;
static const uint32_t EVERY_OFFLINE_MS = 60000;
static const size_t BODY_MAX = 6144;

// ---------------------------------------------------------------- Hilfen
String Klipper::slug(const String& name) {
  String k;
  bool us = true;
  for (int i = 0; i < (int)name.length() && k.length() < 12; i++) {
    unsigned char c = name[i];
    if (c == 0xC3 && i + 1 < (int)name.length()) {    // Umlaute (UTF-8)
      unsigned char d = name[i + 1];
      const char* rep = d == 0xA4 || d == 0x84 ? "ae" : d == 0xB6 || d == 0x96 ? "oe" : d == 0xBC || d == 0x9C ? "ue" : d == 0x9F ? "ss" : nullptr;
      if (rep) { k += rep; us = false; i++; continue; }
    }
    if (c >= 'A' && c <= 'Z') c = c - 'A' + 'a';
    if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) { k += (char)c; us = false; }
    else if (!us) { k += '_'; us = true; }
  }
  while (k.endsWith("_")) k = k.substring(0, k.length() - 1);
  return k.length() ? k : String("drucker");
}

String Klipper::url(const String& host) {
  String h = host;
  h.trim();
  if (h.startsWith("http://")) h = h.substring(7);
  while (h.endsWith("/")) h = h.substring(0, h.length() - 1);
  if (h.indexOf(':') < 0) h += ":7125";                 // Moonraker-Standardport
  return "http://" + h + "/printer/objects/query?print_stats&virtual_sdcard&display_status&extruder&heater_bed";
}

String Klipper::duration(float sec) {
  if (!(sec >= 0)) return "";
  uint32_t m = (uint32_t)(sec / 60 + 0.5f);
  if (m < 60) return String(m) + " min";
  char b[16];
  snprintf(b, sizeof b, "%lu:%02lu h", (unsigned long)(m / 60), (unsigned long)(m % 60));
  return b;
}

String Klipper::parse(const String& body, KlipperPrinter& p) {
  if (!body.length() || body[0] != '{') return "keine Moonraker-Antwort";
  JsonDocument filter;
  JsonObject f = filter["result"]["status"].to<JsonObject>();
  f["print_stats"]["state"] = true;
  f["print_stats"]["filename"] = true;
  f["print_stats"]["print_duration"] = true;
  f["print_stats"]["message"] = true;
  f["print_stats"]["info"]["current_layer"] = true;
  f["print_stats"]["info"]["total_layer"] = true;
  f["virtual_sdcard"]["progress"] = true;
  f["display_status"]["progress"] = true;
  f["extruder"]["temperature"] = true;
  f["extruder"]["target"] = true;
  f["heater_bed"]["temperature"] = true;
  f["heater_bed"]["target"] = true;
  filter["error"]["message"] = true;
  JsonDocument doc;
  if (deserializeJson(doc, body, DeserializationOption::Filter(filter))) return "Antwort unlesbar";
  if (!doc["error"].isNull()) return String("Moonraker: ") + (doc["error"]["message"] | "Fehler");
  JsonVariantConst st = doc["result"]["status"];
  if (st.isNull() || st["print_stats"].isNull()) return "Antwort ohne print_stats";
  p.state = st["print_stats"]["state"] | "";
  p.file = st["print_stats"]["filename"] | "";
  p.message = st["print_stats"]["message"] | "";
  p.printDur = st["print_stats"]["print_duration"] | 0.0f;
  p.layer = st["print_stats"]["info"]["current_layer"] | -1;
  p.layers = st["print_stats"]["info"]["total_layer"] | -1;
  float dp = st["display_status"]["progress"] | 0.0f;   // M73 aus dem Slicer, sonst Dateifortschritt
  float vp = st["virtual_sdcard"]["progress"] | 0.0f;
  p.progress = constrain(dp > 0 ? dp : vp, 0.0f, 1.0f);
  p.nozzle = st["extruder"]["temperature"] | NAN;
  p.nozzleT = st["extruder"]["target"] | NAN;
  p.bed = st["heater_bed"]["temperature"] | NAN;
  p.bedT = st["heater_bed"]["target"] | NAN;
  return "";
}

static const char* stateText(const String& s) {
  if (s == "printing") return "druckt";
  if (s == "paused") return "pausiert";
  if (s == "complete") return "fertig";
  if (s == "cancelled") return "abgebrochen";
  if (s == "error") return "Fehler";
  if (s == "standby") return "bereit";
  return "unbekannt";
}

static float remainSec(const KlipperPrinter& p) {
  if (p.progress < 0.01f || p.printDur <= 0) return NAN;
  return p.printDur / p.progress - p.printDur;
}

// ---------------------------------------------------------------- Einstellungen
void Klipper::begin() {
  if (!mutex) mutex = xSemaphoreCreateMutex();
  Preferences p;
  if (!p.begin("klip", true)) return;
  String js = p.getString("cfg", "");
  p.end();
  JsonDocument d;
  if (js.length() && deserializeJson(d, js) == DeserializationError::Ok) {
    for (JsonObject o : d.as<JsonArray>()) {
      if ((int)printers.size() >= MAX) break;
      KlipperPrinter k;
      k.name = o["name"] | "";
      k.host = o["host"] | "";
      k.key = o["key"] | "";
      k.on = o["on"] | true;
      if (k.name.length() && k.host.length()) printers.push_back(k);
    }
  }
}

void Klipper::save() {
  JsonDocument d;
  JsonArray a = d.to<JsonArray>();
  for (auto& k : printers) {
    JsonObject o = a.add<JsonObject>();
    o["name"] = k.name;
    o["host"] = k.host;
    if (k.key.length()) o["key"] = k.key;
    o["on"] = k.on;
  }
  String s;
  serializeJson(d, s);
  Preferences p;
  p.begin("klip", false);
  p.putString("cfg", s);
  p.end();
}

String Klipper::configure(JsonVariantConst d) {
  if (String(d["action"] | "") == "refresh") {
    for (auto& k : printers) k.nextAt = millis();
    return "";
  }
  if (!d["printers"].is<JsonArrayConst>()) return "printers: Liste erwartet";
  if (busy) return "Abruf laeuft gerade, gleich nochmal";
  std::vector<KlipperPrinter> n;
  for (JsonVariantConst o : d["printers"].as<JsonArrayConst>()) {
    if ((int)n.size() >= MAX) return String("hoechstens ") + MAX + " Drucker";
    KlipperPrinter k;
    k.name = o["name"] | "";
    k.host = o["host"] | "";
    k.name.trim();
    k.host.trim();
    if (!k.name.length() && !k.host.length()) continue;   // leere Zeile
    if (!k.name.length() || k.name.length() > 24) return "Name: 1..24 Zeichen";
    if (!k.host.length() || k.host.length() > 64 || k.host.indexOf(' ') >= 0 || (k.host.indexOf('/') >= 0 && !k.host.startsWith("http://")))
      return "Adresse: IP oder Name, optional :Port (z. B. 192.168.1.20 oder drucker.local:7125)";
    for (auto& x : n) if (slug(x.name) == slug(k.name)) return "zwei Drucker mit gleichem Namen";
    // API-Key: "********" = unveraendert lassen
    String key = o["key"] | "";
    if (key == "********") {
      for (auto& old : printers) if (old.name == k.name) key = old.key;
    }
    k.key = key;
    k.on = o["on"] | true;
    for (auto& old : printers)                       // Zustand behalten, wenn sich nur Kleinkram aendert
      if (old.name == k.name && old.host == k.host) {
        k.state = old.state; k.file = old.file; k.progress = old.progress; k.printDur = old.printDur;
        k.nozzle = old.nozzle; k.nozzleT = old.nozzleT; k.bed = old.bed; k.bedT = old.bedT;
        k.reachable = old.reachable; k.fetchedAt = old.fetchedAt; k.ever = old.ever;
        k.layer = old.layer; k.layers = old.layers;
      }
    n.push_back(k);
  }
  for (auto& old : printers) {                       // entfernte/umbenannte: Messwerte verwerfen
    bool keep = false;
    for (auto& k : n) if (slug(k.name) == slug(old.name)) keep = true;
    if (!keep && onDrop) onDrop("kl_" + slug(old.name));
  }
  printers = n;
  save();
  return "";
}

// ---------------------------------------------------------------- Abfrage (Hintergrund)
void Klipper::loop(uint32_t now, bool allowStart) {
  if (ready) {
    if (mutex) xSemaphoreTake((SemaphoreHandle_t)mutex, portMAX_DELAY);
    String body = resBody, err = resErr;
    int code = resCode;
    resBody = ""; resErr = "";
    ready = false;
    if (mutex) xSemaphoreGive((SemaphoreHandle_t)mutex);
    busy = false;
    if (cur >= 0 && cur < (int)printers.size()) {
      KlipperPrinter& p = printers[cur];
      p.fetchedAt = now;
      String prev = p.state;
      if (!err.length() && code == 401) err = "API-Key falsch oder noetig (401)";
      else if (!err.length() && code != 200) err = "HTTP " + String(code);
      if (!err.length()) err = parse(body, p);
      p.error = err;
      p.reachable = !err.length();
      if (p.reachable) {
        p.ever = true;
        if ((prev == "printing" || prev == "paused") && p.state == "complete" && onFinished) {
          String t = p.name + ": Druck fertig";
          if (p.file.length()) t += " - " + p.file;
          if (p.printDur > 0) t += " (" + duration(p.printDur) + ")";
          onFinished(t);
        }
        apply(p, now);
      }
      bool printing = p.state == "printing" || p.state == "paused";
      p.nextAt = now + (!p.reachable ? EVERY_OFFLINE_MS : printing ? EVERY_PRINTING_MS : EVERY_IDLE_MS);
    }
    cur = -1;
  }
  if (!allowStart || busy || WiFi.status() != WL_CONNECTED) return;
  for (size_t i = 0; i < printers.size(); i++) {
    KlipperPrinter& p = printers[i];
    if (!p.on) continue;
    if (p.fetchedAt && (int32_t)(now - p.nextAt) < 0) continue;   // noch nicht dran
    cur = i;
    reqUrl = url(p.host);
    reqKey = p.key;
    busy = true;
    if (xTaskCreate(taskFn, "klip", 6144, this, 1, nullptr) != pdPASS) {
      busy = false;
      cur = -1;
      p.error = "kein Speicher fuer den Abruf";
      p.fetchedAt = now;
      p.nextAt = now + EVERY_OFFLINE_MS;
    }
    break;
  }
}

// Achtung: vTaskDelete(nullptr) kehrt nicht zurueck, lokale Objekte wuerden nie abgebaut (Speicherleck je Abruf).
// Deshalb steckt die Arbeit in taskRun(): beim Ruecksprung sind alle Strings/Clients freigegeben.
void Klipper::taskFn(void* arg) {
  ((Klipper*)arg)->taskRun();
  vTaskDelete(nullptr);
}

void Klipper::taskRun() {
  Klipper* self = this;
  String body, err;
  int code = 0;
  WiFiClient c;
  HTTPClient http;
  http.setTimeout(5000);
  http.setConnectTimeout(4000);
  http.useHTTP10(true);
  if (!http.begin(c, self->reqUrl)) {
    err = "Adresse ungueltig";
  } else {
    if (self->reqKey.length()) http.addHeader("X-Api-Key", self->reqKey);
    code = http.GET();
    if (code < 0) err = "nicht erreichbar";
    else if (code == 200) {
      Stream* s = http.getStreamPtr();
      int total = http.getSize();
      uint32_t t0 = millis();
      char buf[256];
      while (millis() - t0 < 6000) {
        int a = s->available();
        if (a > 0) {
          int n = s->readBytes(buf, min(a, (int)sizeof buf));
          if (body.length() + n > BODY_MAX) { err = "Antwort zu gross"; break; }
          body.concat(buf, n);
          if (total > 0 && (int)body.length() >= total) break;
        } else if (!c.connected() || (total > 0 && (int)body.length() >= total)) {
          break;
        } else {
          delay(5);
        }
      }
    }
    http.end();
  }
  if (self->mutex) xSemaphoreTake((SemaphoreHandle_t)self->mutex, portMAX_DELAY);
  self->resBody = body;
  self->resErr = err;
  self->resCode = code;
  self->ready = true;
  if (self->mutex) xSemaphoreGive((SemaphoreHandle_t)self->mutex);
}

// Messwerte fuer die Dienste
void Klipper::apply(KlipperPrinter& p, uint32_t now) {
  if (!onValue) return;
  String k = "kl_" + slug(p.name);
  int pct = (int)(p.progress * 100 + 0.5f);
  String t, s = "ok";
  if (p.state == "printing") {
    t = String(pct) + "%";
    float r = remainSec(p);
    if (r == r) t += " " + duration(r);
  } else if (p.state == "paused") {
    t = "Pause " + String(pct) + "%";
    s = "warn";
  } else if (p.state == "error") {
    t = "Fehler";
    s = "err";
  } else {
    t = stateText(p.state);
    if (p.state == "complete") pct = 100;
  }
  JsonDocument d;
  d["v"] = pct;
  d["t"] = t;
  d["s"] = s;
  String js;
  serializeJson(d, js);
  onValue(k, js, p.name + " – Druck");
  if (p.nozzle == p.nozzle) onValue(k + "_duese", String(p.nozzle, 1), p.name + " – Düse °C");
  if (p.bed == p.bed) onValue(k + "_bett", String(p.bed, 1), p.name + " – Bett °C");
  float r = remainSec(p);
  if (p.state == "printing" && r == r) onValue(k + "_rest", String((int)(r / 60 + 0.5f)), p.name + " – Restzeit min");
}

void Klipper::faults(std::vector<Fault>& out) const {
  for (auto& p : printers) {
    if (!p.on || !p.reachable) continue;
    if (p.state == "error")
      out.push_back({"klip:" + slug(p.name), p.name + ": Druckfehler" + (p.message.length() ? " (" + p.message + ")" : String("")), BEEP_STOERUNG});
    else if (p.state == "paused")
      out.push_back({"klip:" + slug(p.name), p.name + ": Druck pausiert", BEEP_STOERUNG});
  }
}

void Klipper::stateJson(JsonObject o, uint32_t now) {
  o["busy"] = (bool)busy;
  JsonArray a = o["printers"].to<JsonArray>();
  for (auto& p : printers) {
    JsonObject x = a.add<JsonObject>();
    x["name"] = p.name;
    x["host"] = p.host;
    x["key"] = p.key.length() ? "********" : "";     // Schluessel nie im Klartext zurueck
    x["on"] = p.on;
    x["source"] = "kl_" + slug(p.name);
    x["reachable"] = p.reachable;
    if (p.fetchedAt) x["ago"] = msSince(now, p.fetchedAt) / 1000;
    if (p.error.length()) x["error"] = p.error;
    if (!p.ever) continue;
    x["state"] = p.state;
    x["state_text"] = stateText(p.state);
    if (p.file.length()) x["file"] = p.file;
    x["progress"] = (int)(p.progress * 100 + 0.5f);
    if (p.printDur > 0) x["duration"] = duration(p.printDur);
    float r = remainSec(p);
    if ((p.state == "printing" || p.state == "paused") && r == r) x["remain"] = duration(r);
    if (p.nozzle == p.nozzle) { x["nozzle"] = roundf(p.nozzle * 10) / 10; x["nozzle_target"] = p.nozzleT; }
    if (p.bed == p.bed) { x["bed"] = roundf(p.bed * 10) / 10; x["bed_target"] = p.bedT; }
    if (p.layers > 0) { x["layer"] = p.layer; x["layers"] = p.layers; }
    if (p.message.length()) x["message"] = p.message;
  }
}
