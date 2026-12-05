// Rss.cpp
#include "Rss.h"
#include "Net.h"
#include "Display.h"     // utf8Next
#include "Json.h"
#include <Preferences.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

// ===================================================== Konfiguration
void Rss::begin(Net* n) {
  net = n;
  mutex = xSemaphoreCreateMutex();
  load();
}

void Rss::lock() { xSemaphoreTake((SemaphoreHandle_t)mutex, portMAX_DELAY); }
void Rss::unlock() { xSemaphoreGive((SemaphoreHandle_t)mutex); }

static String applyJson(RssCfg& out, JsonVariantConst d) {
  RssCfg c = out;
  if (d["feeds"].is<JsonArrayConst>()) {
    JsonArrayConst arr = d["feeds"].as<JsonArrayConst>();
    std::vector<FeedCfg> f;
    for (JsonObjectConst o : arr) {
      FeedCfg fc;
      fc.url = o["url"] | "";
      fc.url.trim();
      fc.name = o["name"] | "";
      fc.name.trim();
      fc.enabled = o["enabled"] | true;
      if (!fc.url.length() && !fc.name.length()) continue;            // leere Zeile ignorieren
      if (!fc.url.startsWith("http://") && !fc.url.startsWith("https://"))
        return "URL muss mit http:// oder https:// beginnen" + (fc.name.length() ? " (" + fc.name + ")" : String(""));
      if (fc.name.length() > 24) return "Name zu lang (max. 24 Zeichen): " + fc.name;
      f.push_back(fc);
    }
    if ((int)f.size() > MAX_FEEDS) return "hoechstens " + String(MAX_FEEDS) + " Feeds";
    c.feeds = f;
  } else if (d["url"].is<const char*>() || d["name"].is<const char*>()) {
    // altes Format mit nur einem Feed -> erster Feed
    if (c.feeds.empty()) c.feeds.push_back(FeedCfg());
    if (d["url"].is<const char*>()) {
      c.feeds[0].url = (const char*)d["url"];
      if (!d["enabled"].is<bool>()) c.enabled = c.feeds[0].url.length() > 0;
    }
    if (d["name"].is<const char*>()) c.feeds[0].name = (const char*)d["name"];
    if (!c.feeds[0].url.length()) c.feeds.erase(c.feeds.begin());
  }
  if (d["enabled"].is<bool>()) c.enabled = d["enabled"];
  if (d["interval"].is<int>()) c.interval = constrain((int)d["interval"], 1, 1440);
  if (d["items"].is<int>()) c.items = constrain((int)d["items"], 1, 30);
  if (d["per_cycle"].is<int>()) c.perCycle = constrain((int)d["per_cycle"], 1, 30);
  out = c;
  return "";
}

void Rss::load() {
  Preferences p;
  p.begin("rss", true);
  String s = p.getString("cfg", "");
  p.end();
  if (s.length()) {
    JsonDocument d;
    if (deserializeJson(d, s) == DeserializationError::Ok) applyJson(cfg, d.as<JsonVariantConst>());
  }
  st.assign(cfg.feeds.size(), FeedState());
}

void Rss::save() {
  JsonDocument d;
  d["enabled"] = cfg.enabled;
  d["interval"] = cfg.interval;
  d["items"] = cfg.items;
  d["per_cycle"] = cfg.perCycle;
  JsonArray a = d["feeds"].to<JsonArray>();
  for (auto& f : cfg.feeds) {
    JsonObject o = a.add<JsonObject>();
    o["name"] = f.name;
    o["url"] = f.url;
    o["enabled"] = f.enabled;
  }
  String s;
  serializeJson(d, s);
  Preferences p;
  p.begin("rss", false);
  p.putString("cfg", s);
  p.end();
}

String Rss::configure(const String& json) {
  JsonDocument d;
  if (deserializeJson(d, json) != DeserializationError::Ok) return "kein gueltiges JSON";
  RssCfg old = cfg;
  String err = applyJson(cfg, d.as<JsonVariantConst>());
  if (err.length()) {
    Serial.printf("[rss] abgelehnt: %s\n", err.c_str());
    return err;
  }
  save();
  // Schlagzeilen nur verwerfen, wenn sich die Feeds selbst geaendert haben
  bool feedsChanged = old.feeds.size() != cfg.feeds.size() || old.items != cfg.items;
  for (size_t i = 0; !feedsChanged && i < cfg.feeds.size(); i++)
    if (old.feeds[i].url != cfg.feeds[i].url) feedsChanged = true;
  lock();
  if (feedsChanged) {
    st.assign(cfg.feeds.size(), FeedState());
    feedPos = 0;
    generation++;
    neverFetched = true;
  }
  unlock();
  if (cfg.enabled && !old.enabled) neverFetched = true;
  for (size_t i = 0; !feedsChanged && i < cfg.feeds.size(); i++)   // Feed eingeschaltet -> gleich holen
    if (cfg.feeds[i].enabled && !old.feeds[i].enabled) neverFetched = true;
  Serial.printf("[rss] %s, %u Feed(s), alle %d min\n", cfg.enabled ? "an" : "aus",
                (unsigned)cfg.feeds.size(), cfg.interval);
  return "";
}

bool Rss::active() const {
  if (!cfg.enabled) return false;
  for (auto& f : cfg.feeds)
    if (f.enabled && f.url.length()) return true;
  return false;
}

bool Rss::due() const {
  if (!active() || busy) return false;
  if (neverFetched) return true;
  uint32_t iv = (uint32_t)cfg.interval * 60000UL;
  if (anyError) iv = min<uint32_t>(iv, 5 * 60000UL);         // nach Fehler spaetestens in 5 min
  return millis() - lastFetch > iv;
}

void Rss::loop(bool allowStart) {
  if (resultReady) {
    lock();
    bool current = (taskGeneration == generation) && resItems.size() == st.size();
    size_t total = 0;
    anyError = false;
    String firstErr;
    if (current) {
      for (size_t i = 0; i < st.size(); i++) {
        if (!taskFeeds[i].enabled) continue;              // war beim Abruf aus -> unveraendert
        if (resErr[i].length() == 0) {
          st[i].items = resItems[i];
          st[i].pos = 0;
        }
        st[i].error = resErr[i];
        st[i].fetched = true;
        if (resErr[i].length()) {
          anyError = true;
          if (!firstErr.length()) firstErr = (cfg.feeds[i].name.length() ? cfg.feeds[i].name : cfg.feeds[i].url) + ": " + resErr[i];
        }
      }
    }
    for (auto& f : st) total += f.items.size();
    resItems.clear();
    resErr.clear();
    resultReady = false;
    unlock();
    busy = false;
    if (current) {
      Serial.printf("[rss] %u Schlagzeilen%s%s\n", (unsigned)total, firstErr.length() ? ", Fehler: " : "", firstErr.c_str());
      if (net) {
        JsonDocument d;
        d["ok"] = !anyError;
        d["count"] = total;
        d["error"] = firstErr;
        JsonArray a = d["feeds"].to<JsonArray>();
        for (size_t i = 0; i < st.size(); i++) {
          JsonObject o = a.add<JsonObject>();
          o["name"] = cfg.feeds[i].name;
          o["count"] = st[i].items.size();
          o["error"] = st[i].error;
        }
        String s;
        serializeJson(d, s);
        net->publish("rss/state", s, true);
      }
    }
  }
  if (allowStart && WiFi.status() == WL_CONNECTED && due()) startFetch();
}

bool Rss::hasItems() {
  lock();
  bool r = false;
  for (size_t i = 0; i < st.size(); i++)
    if (cfg.feeds[i].enabled && !st[i].items.empty()) r = true;
  unlock();
  return r;
}

String Rss::nextText() {
  lock();
  String out;
  size_t n = st.size();
  for (size_t k = 0; k < n; k++) {
    size_t idx = (feedPos + k) % n;
    FeedState& f = st[idx];
    if (!cfg.feeds[idx].enabled || f.items.empty()) continue;
    int cnt = constrain(cfg.perCycle, 1, (int)f.items.size());
    for (int i = 0; i < cnt; i++) {
      if (i) out += "  +++  ";
      out += f.items[f.pos % f.items.size()];
      f.pos = (f.pos + 1) % f.items.size();
    }
    if (cfg.feeds[idx].name.length()) out = cfg.feeds[idx].name + ": " + out;
    feedPos = idx + 1;                   // naechstes Mal der naechste Feed
    break;
  }
  unlock();
  return out;
}

void Rss::stateJson(JsonObject o) {
  o["enabled"] = cfg.enabled;
  o["interval"] = cfg.interval;
  o["items"] = cfg.items;
  o["per_cycle"] = cfg.perCycle;
  o["max_feeds"] = MAX_FEEDS;
  o["busy"] = (bool)busy;
  if (!neverFetched) o["age"] = (millis() - lastFetch) / 1000;
  JsonArray a = o["feeds"].to<JsonArray>();
  lock();
  for (size_t i = 0; i < cfg.feeds.size(); i++) {
    JsonObject f = a.add<JsonObject>();
    f["name"] = cfg.feeds[i].name;
    f["url"] = cfg.feeds[i].url;
    f["enabled"] = cfg.feeds[i].enabled;
    f["fetched"] = st[i].fetched;
    f["error"] = st[i].error;
    JsonArray t = f["titles"].to<JsonArray>();
    for (auto& s : st[i].items) t.add(s);
  }
  unlock();
}

// ===================================================== Abruf im Task
void Rss::startFetch() {
  busy = true;
  neverFetched = false;
  lastFetch = millis();
  taskFeeds = cfg.feeds;
  taskMax = cfg.items;
  taskGeneration = generation;
  // TLS braucht ordentlich Stack
  if (xTaskCreate(taskFn, "rss", 12288, this, 1, nullptr) != pdPASS) {
    busy = false;
    anyError = true;
  }
}

static std::vector<String> fetchTitles(String url, int maxItems, String& err) {
  std::vector<String> titles;
  for (int hop = 0; hop < 4; hop++) {
    bool https = url.startsWith("https://");
    WiFiClient plain;
    WiFiClientSecure secure;
    WiFiClient* client = &plain;
    if (https) {
      secure.setInsecure();                 // Zertifikat wird nicht geprueft
      client = &secure;
    }
    HTTPClient http;
    http.setTimeout(10000);
    http.setConnectTimeout(8000);
    http.useHTTP10(true);                   // kein chunked encoding
    http.setUserAgent("statusdisplay/1.0");
    const char* hdrs[] = {"Location"};
    http.collectHeaders(hdrs, 1);
    if (!http.begin(*client, url)) {
      err = "URL ungueltig";
      return titles;
    }
    int code = http.GET();
    if (code == 301 || code == 302 || code == 303 || code == 307 || code == 308) {
      String loc = http.header("Location");
      http.end();
      if (!loc.length()) { err = "Weiterleitung ohne Ziel"; return titles; }
      if (loc.startsWith("/")) {
        int p = url.indexOf('/', url.indexOf("://") + 3);
        url = (p > 0 ? url.substring(0, p) : url) + loc;
      } else {
        url = loc;
      }
      continue;
    }
    if (code != 200) {
      err = code < 0 ? HTTPClient::errorToString(code) : ("HTTP " + String(code));
      http.end();
      return titles;
    }
    Stream* s = http.getStreamPtr();
    uint32_t t0 = millis();
    titles = rssParse([&](char* buf, int maxLen) -> int {
      while (millis() - t0 < 20000) {
        int a = s->available();
        if (a > 0) return s->readBytes(buf, min(a, maxLen));
        if (!client->connected()) return 0;
        delay(5);
      }
      return 0;
    }, maxItems);
    http.end();
    if (titles.empty()) err = "keine Eintraege gefunden";
    return titles;
  }
  err = "zu viele Weiterleitungen";
  return titles;
}

// Achtung: vTaskDelete(nullptr) kehrt nicht zurueck, lokale Objekte wuerden nie abgebaut (Speicherleck je Abruf).
// Deshalb steckt die Arbeit in taskRun(): beim Ruecksprung sind alle Strings/Clients freigegeben.
void Rss::taskFn(void* arg) {
  ((Rss*)arg)->taskRun();
  vTaskDelete(nullptr);
}

void Rss::taskRun() {
  Rss* self = this;
  std::vector<std::vector<String>> items(self->taskFeeds.size());
  std::vector<String> errs(self->taskFeeds.size());
  for (size_t i = 0; i < self->taskFeeds.size(); i++) {      // nacheinander, Fehler betreffen nur ihren Feed
    if (!self->taskFeeds[i].enabled) continue;
    items[i] = fetchTitles(self->taskFeeds[i].url, self->taskMax, errs[i]);
  }
  self->lock();
  self->resItems = items;
  self->resErr = errs;
  self->resultReady = true;
  self->unlock();
}

// ===================================================== Parser
static int findIn(const char* b, int len, const char* needle) {
  int nl = strlen(needle);
  for (int i = 0; i + nl <= len; i++)
    if (memcmp(b + i, needle, nl) == 0) return i;
  return -1;
}

std::vector<String> rssParse(ReadFn read, int maxItems) {
  std::vector<String> titles;
  static const int CAP = 3072;
  char* buf = (char*)malloc(CAP);
  if (!buf) return titles;
  int len = 0;
  int state = 0;      // 0: suche Eintrag, 1: suche <title, 2: suche '>', 3: lese bis </title>
  long total = 0;
  auto drop = [&](int k) { memmove(buf, buf + k, len - k); len -= k; };
  while ((int)titles.size() < maxItems) {
    bool progress = true;
    while (progress && (int)titles.size() < maxItems) {
      progress = false;
      if (state == 0) {
        int i = findIn(buf, len, "<item"), j = findIn(buf, len, "<entry");
        int k = (i >= 0 && (j < 0 || i < j)) ? i : j;
        if (k >= 0) { drop(k + 5); state = 1; progress = true; }
        else if (len > 6) drop(len - 6);
      } else if (state == 1) {
        int k = findIn(buf, len, "<title");
        if (k >= 0) { drop(k + 6); state = 2; progress = true; }
        else if (len > 6) drop(len - 6);
      } else if (state == 2) {
        int k = findIn(buf, len, ">");
        if (k >= 0) { drop(k + 1); state = 3; progress = true; }
        else len = 0;
      } else {
        int k = findIn(buf, len, "</title>");
        if (k >= 0) {
          String t = rssClean(buf, k);
          if (t.length()) titles.push_back(t);
          drop(k + 8);
          state = 0;
          progress = true;
        } else if (len > 2048) {     // kaputter Feed -> Titel verwerfen
          len = 0;
          state = 0;
        }
      }
    }
    if ((int)titles.size() >= maxItems) break;
    int n = read(buf + len, CAP - len);
    if (n <= 0) break;
    len += n;
    total += n;
    if (total > 400000) break;       // Sicherheitsgrenze
  }
  free(buf);
  return titles;
}

// ---- Text saeubern: CDATA, Entities, Tags, Sonderzeichen
static void putUtf8(String& o, uint32_t cp) {
  if (cp < 0x80) o += (char)cp;
  else if (cp < 0x800) { o += (char)(0xC0 | (cp >> 6)); o += (char)(0x80 | (cp & 0x3F)); }
  else if (cp < 0x10000) {
    o += (char)(0xE0 | (cp >> 12)); o += (char)(0x80 | ((cp >> 6) & 0x3F)); o += (char)(0x80 | (cp & 0x3F));
  }
}

static String decodeEntities(const String& in) {
  if (in.indexOf('&') < 0) return in;
  String o;
  o.reserve(in.length());
  int n = in.length();
  for (int i = 0; i < n; i++) {
    char c = in[i];
    if (c == '&') {
      int j = in.indexOf(';', i);
      if (j > i && j - i <= 10) {
        String e = in.substring(i + 1, j);
        long cp = -1;
        if (e.startsWith("#x") || e.startsWith("#X")) cp = strtol(e.c_str() + 2, nullptr, 16);
        else if (e.startsWith("#")) cp = strtol(e.c_str() + 1, nullptr, 10);
        else if (e == "amp") cp = '&';
        else if (e == "lt") cp = '<';
        else if (e == "gt") cp = '>';
        else if (e == "quot") cp = '"';
        else if (e == "apos") cp = '\'';
        else if (e == "nbsp") cp = ' ';
        if (cp > 0) { putUtf8(o, cp); i = j; continue; }
      }
    }
    o += c;
  }
  return o;
}

static const char* replacement(uint16_t cp) {
  switch (cp) {
    case 0x201E: case 0x201C: case 0x201D: case 0x00AB: case 0x00BB: return "\"";
    case 0x201A: case 0x2018: case 0x2019: case 0x00B4: case '`': return "'";
    case 0x2013: case 0x2014: case 0x2212: case 0x2022: case 0x00B7: return "-";
    case 0x2026: return "...";
    case 0x00A0: case '\t': case '\r': case '\n': return " ";
    case 0x20AC: return "EUR";
    case 0x00E9: case 0x00E8: case 0x00EA: return "e";
    case 0x00E1: case 0x00E0: case 0x00E2: return "a";
    case 0x00F3: case 0x00F2: return "o";
    case 0x00E7: return "c";
    case 0x00F1: return "n";
  }
  return nullptr;
}

String rssClean(const char* s, int len) {
  String t;
  t.reserve(len);
  for (int i = 0; i < len; i++) t += s[i];
  t.replace("<![CDATA[", "");
  t.replace("]]>", "");
  t = decodeEntities(decodeEntities(t));   // 2x: Feeds kodieren oft doppelt (&amp;quot;)
  // Tags entfernen, Sonderzeichen ersetzen, Leerraum zusammenfassen
  String o;
  o.reserve(t.length());
  bool inside = false, space = true;
  const char* p = t.c_str();
  while (*p) {
    const char* start = p;
    uint16_t cp = utf8Next(p);
    if (cp == '<') { inside = true; continue; }
    if (cp == '>') { inside = false; continue; }
    if (inside) continue;
    const char* r = replacement(cp);
    if (r && r[0] == ' ' && !r[1]) {
      if (!space) o += ' ';
      space = true;
      continue;
    }
    if (r) o += r;
    else if (cp == ' ') { if (!space) o += ' '; space = true; continue; }
    else for (const char* q = start; q < p; q++) o += *q;
    space = false;
  }
  o.trim();
  return o;
}
