// OnlineUpdate.cpp - Firmware-Update von den GitHub-Releases (siehe OnlineUpdate.h)
#include "OnlineUpdate.h"
#include "Board.h"
#include "Display.h"
#include "Net.h"              // timeValid()
#include "GithubCerts.h"
#include <Preferences.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <Update.h>
#include <mbedtls/sha256.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#if WDT_SEC
#include <esp_task_wdt.h>
#endif

FwOnline fwOnline;

static const uint32_t CHECK_EVERY_MS = 24UL * 3600 * 1000;   // taeglich
static const uint32_t RETRY_MS = 3600UL * 1000;              // nach Fehler in einer Stunde nochmal
static const uint32_t FIRST_MS = 90UL * 1000;                // erste Pruefung 90 s nach dem Start
static const size_t JSON_MAX = 2048;                         // release.json ist ein paar hundert Byte

// ---------------------------------------------------------------- Hilfen
String FwOnline::urlLatest() {
  return String("https://github.com/") + FW_REPO + "/releases/latest/download/release.json";
}

String FwOnline::urlRelease(const String& version, const String& file) {
  return String("https://github.com/") + FW_REPO + "/releases/download/v" + version + "/" + file;
}

int FwOnline::cmpVer(const String& a, const String& b) {
  // Zahlen zwischen den Punkten vergleichen; fehlende Teile = 0 ("3.2" == "3.2.0")
  unsigned ia = 0, ib = 0;
  while (ia < a.length() || ib < b.length()) {
    long na = 0, nb = 0;
    while (ia < a.length() && a[ia] != '.') { if (isdigit((unsigned char)a[ia])) na = na * 10 + (a[ia] - '0'); ia++; }
    while (ib < b.length() && b[ib] != '.') { if (isdigit((unsigned char)b[ib])) nb = nb * 10 + (b[ib] - '0'); ib++; }
    if (na != nb) return na < nb ? -1 : 1;
    ia++; ib++;
  }
  return 0;
}

String FwOnline::parse(const String& body, const char* board, ReleaseInfo& out) {
  if (!body.length() || body[0] != '{') return "keine release.json";
  JsonDocument doc;
  if (deserializeJson(doc, body)) return "release.json unlesbar";
  String v = doc["version"] | "";
  if (!v.length() || v.length() > 12) return "release.json ohne Version";
  out.version = v;
  JsonVariantConst f = doc["files"][board];
  if (f.isNull()) return String("keine Datei fuer ") + mcuName(BOARD_MCU);
  out.file = f["file"] | "";
  out.size = f["size"] | 0;
  out.sha256 = f["sha256"] | "";
  out.sha256.toLowerCase();
  if (!out.file.length() || out.file.indexOf('/') >= 0 || !out.size || out.sha256.length() != 64)
    return "release.json unvollstaendig";
  return "";
}

const char* FwOnline::errText(uint8_t e) {
  switch (e) {
    case OUPD_NET: return "GitHub nicht erreichbar (Internet oder Zertifikat)";
    case OUPD_NO_RELEASE: return "kein Release fuer diese Version auf GitHub";
    case OUPD_NO_FILE: return "im Release keine Datei fuer diesen Chip";
    case OUPD_SHA: return "Pruefsumme passt nicht - nicht installiert";
    case OUPD_TIME: return "Uhrzeit noch nicht gestellt (NTP)";
    case OUPD_BUSY: return "anderer Abruf laeuft, gleich nochmal";
    case 2: return "Groesse passt nicht / kein Platz";
    case 3: return "Abbruch beim Laden";
    case 4: return "Pruefung fehlgeschlagen";
    default: return e ? "Fehler" : "";
  }
}

// TLS mit den Wurzeln aus GithubCerts.h, Umleitung github.com -> release-assets.githubusercontent.com
static void prepare(WiFiClientSecure& c, HTTPClient& http) {
  c.setCACert(GITHUB_ROOT_CAS);
  http.setTimeout(15000);
  http.setConnectTimeout(10000);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.setRedirectLimit(5);
  http.setUserAgent("statusdisplay/" FW_VERSION);
  http.useHTTP10(true);                            // kein chunked encoding
}

int githubGet(const String& url, String& body, size_t maxLen) {
  WiFiClientSecure c;
  HTTPClient http;
  prepare(c, http);
  if (!http.begin(c, url)) return -100;
  int code = http.GET();
  if (code == 200) {
    Stream* s = http.getStreamPtr();
    int total = http.getSize();
    uint32_t t0 = millis();
    char buf[256];
    while (millis() - t0 < 15000) {
      int a = s->available();
      if (a > 0) {
        int n = s->readBytes(buf, min(a, (int)sizeof buf));
        if (body.length() + n > maxLen) { code = -101; break; }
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
  return code;
}

// ---------------------------------------------------------------- Einstellungen
void FwOnline::load() {
  if (!mutex) mutex = xSemaphoreCreateMutex();
  Preferences p;
  if (!p.begin("oupd", true)) return;
  daily = p.getBool("daily", true);
  p.end();
}

void FwOnline::save() {
  Preferences p;
  p.begin("oupd", false);
  p.putBool("daily", daily);
  p.end();
}

String FwOnline::configure(JsonVariantConst d) {
  if (d["daily"].is<bool>()) {
    daily = d["daily"];
    save();
  }
  return "";
}

void FwOnline::lock() { if (mutex) xSemaphoreTake((SemaphoreHandle_t)mutex, portMAX_DELAY); }
void FwOnline::unlock() { if (mutex) xSemaphoreGive((SemaphoreHandle_t)mutex); }

// ---------------------------------------------------------------- Pruefen (Hintergrund)
void FwOnline::loop(uint32_t now, bool allowStart) {
  if (ready) {
    lock();
    String body = resBody, err = resErr;
    resBody = ""; resErr = "";
    ready = false;
    unlock();
    busy = false;
    checked = true;
    checkedAt = now;
    ReleaseInfo r;
    if (!err.length()) err = parse(body, BOARD_REL, r);
    error = err;
    if (!err.length()) latest = r;
    if (err.length()) Serial.printf("[oupd] Pruefen: %s\n", err.c_str());
    else Serial.printf("[oupd] neueste Version %s (laeuft: %s)%s\n", r.version.c_str(), FW_VERSION, newer() ? " - Update verfuegbar" : "");
  }
  if (!allowStart || busy || !strlen(FW_REPO) || WiFi.status() != WL_CONNECTED || !timeValid()) return;
  bool due = force;
  if (!due && daily) {
    if (!checked) due = now > FIRST_MS;
    else due = msSince(now, checkedAt) > (error.length() ? RETRY_MS : CHECK_EVERY_MS);
  }
  if (due) start();
}

void FwOnline::start() {
  force = false;
  busy = true;
  if (xTaskCreate(taskFn, "oupd", 12288, this, 1, nullptr) != pdPASS) {   // TLS braucht viel Stack
    busy = false;
    checked = true;
    checkedAt = millis();
    error = "kein Speicher fuer den Abruf";
  }
}

// Achtung: vTaskDelete(nullptr) kehrt nicht zurueck, lokale Objekte wuerden nie abgebaut (Speicherleck je Abruf).
// Deshalb steckt die Arbeit in taskRun(): beim Ruecksprung sind alle Strings/Clients freigegeben.
void FwOnline::taskFn(void* arg) {
  ((FwOnline*)arg)->taskRun();
  vTaskDelete(nullptr);
}

void FwOnline::taskRun() {
  FwOnline* self = this;
  String body, err;
  int code = githubGet(urlLatest(), body, JSON_MAX);
  if (code == 404) err = "noch kein Release auf GitHub";
  else if (code != 200) err = code < 0 ? String("GitHub nicht erreichbar (") + code + ")" : "HTTP " + String(code);
  self->lock();
  self->resBody = body;
  self->resErr = err;
  self->ready = true;
  self->unlock();
}

void FwOnline::stateJson(JsonObject o, uint32_t now) {
  o["repo"] = FW_REPO;
  o["current"] = FW_VERSION;
  o["board"] = BOARD_NAME;
  o["daily"] = daily;
  o["checking"] = (bool)busy;
  if (checked) o["checked_s"] = msSince(now, checkedAt) / 1000;
  if (latest.version.length()) {
    o["latest"] = latest.version;
    o["file"] = latest.file;
    o["size"] = latest.size;
  }
  o["newer"] = newer();
  if (error.length()) o["error"] = error;
  if (pendingVer.length()) o["installing"] = pendingVer;
  if (lastErr) {
    o["install_error"] = errText(lastErr);
    o["install_version"] = lastErrVer;
  }
  o["releases"] = String("https://github.com/") + FW_REPO + "/releases";
}

// ---------------------------------------------------------------- Installieren (blockierend)
uint8_t FwOnline::install(Display& d, const String& version) {
  Serial.printf("[oupd] Installiere %s fuer %s\n", version.c_str(), BOARD_NAME);
  bool wasOn = d.isOn();
  d.power(true);
  auto bar = [&](int pct) {
    d.clear();
    d.text("Online", 0);
    int x0 = d.textWidth("Online") + 3, w = d.W - x0 - 1;
    d.rect(x0, 1, w, 6);
    d.fillRect(x0 + 1, 2, (w - 2) * pct / 100, 4);
    d.show();
  };
  auto fail = [&](uint8_t e) -> uint8_t {
    Serial.printf("[oupd] Update %s fehlgeschlagen: %s\n", version.c_str(), errText(e));
    lastErr = e;
    lastErrVer = version;
    d.clear();
    d.text("Update Fehler", 0);
    d.show();
    delay(1500);
    d.power(wasOn);
    return e;
  };
  bar(0);
  if (!timeValid()) return fail(OUPD_TIME);
  if (busy) return fail(OUPD_BUSY);

  // 1. release.json dieser Version
  String body;
  int code = githubGet(urlRelease(version, "release.json"), body, JSON_MAX);
  if (code == 404) return fail(OUPD_NO_RELEASE);
  if (code != 200) return fail(OUPD_NET);
  ReleaseInfo r;
  String perr = parse(body, BOARD_REL, r);
  if (perr.length()) return fail(r.version.length() ? OUPD_NO_FILE : OUPD_NO_RELEASE);

  // 2. Datei laden, SHA-256 mitrechnen, erst bei passender Summe aktivieren
  WiFiClientSecure c;
  HTTPClient http;
  prepare(c, http);
  if (!http.begin(c, urlRelease(version, r.file))) return fail(OUPD_NET);
  code = http.GET();
  if (code != 200) {
    http.end();
    return fail(code == 404 ? OUPD_NO_FILE : OUPD_NET);
  }
  int len = http.getSize();
  if (len <= 0 || (uint32_t)len != r.size || !Update.begin(len)) {
    http.end();
    return fail(2);
  }
  mbedtls_sha256_context sha;
  mbedtls_sha256_init(&sha);
  mbedtls_sha256_starts(&sha, 0);
  uint8_t err = 0;
  {
    Stream* st = http.getStreamPtr();
    static uint8_t buf[1024];
    int got = 0, lastPct = -1;
    uint32_t lastData = millis();
    while (got < len) {
      int a = st->available();
      if (a > 0) {
        int n = st->readBytes((char*)buf, min(min(a, (int)sizeof buf), len - got));
        if (n <= 0) { err = 3; break; }
        mbedtls_sha256_update(&sha, buf, n);
        if (Update.write(buf, n) != (size_t)n) { err = 3; break; }
        got += n;
        lastData = millis();
        int pct = (int)((int64_t)got * 100 / len);
        if (pct != lastPct) { lastPct = pct; bar(pct); }
      } else {
        if (millis() - lastData > 20000) { err = 3; break; }
        delay(2);
      }
#if WDT_SEC
      esp_task_wdt_reset();
#endif
    }
  }
  uint8_t dig[32];
  mbedtls_sha256_finish(&sha, dig);
  mbedtls_sha256_free(&sha);
  http.end();
  if (!err) {
    char hex[65];
    for (int i = 0; i < 32; i++) snprintf(hex + i * 2, 3, "%02x", dig[i]);
    if (r.sha256 != hex) err = OUPD_SHA;
  }
  if (err) {
    Update.abort();
    return fail(err);
  }
  if (!Update.end(true)) return fail(4);
  Serial.printf("[oupd] %s installiert, Neustart\n", version.c_str());
  bar(100);
  delay(300);
  ESP.restart();
  return 0;
}
