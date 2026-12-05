// Fetch.cpp - siehe Fetch.h
#include "Fetch.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

String httpGetStream(String url, const std::function<bool(const char*, int)>& sink, uint32_t timeoutMs) {
  url.trim();
  if (url.startsWith("webcal://")) url = "https://" + url.substring(9);
  for (int hop = 0; hop < 4; hop++) {
    bool https = url.startsWith("https://");
    if (!https && !url.startsWith("http://")) return "Adresse muss mit http:// oder https:// beginnen";
    WiFiClient plain;
    WiFiClientSecure secure;
    WiFiClient* client = &plain;
    if (https) {
      secure.setInsecure();                 // Zertifikat wird nicht geprueft (oeffentliche Daten)
      client = &secure;
    }
    HTTPClient http;
    http.setTimeout(10000);
    http.setConnectTimeout(8000);
    http.useHTTP10(true);                   // kein chunked encoding
    http.setUserAgent("statusdisplay/1.0");
    const char* hdrs[] = {"Location"};
    http.collectHeaders(hdrs, 1);
    if (!http.begin(*client, url)) return "Adresse ungueltig";
    int code = http.GET();
    if (code == 301 || code == 302 || code == 303 || code == 307 || code == 308) {
      String loc = http.header("Location");
      http.end();
      if (!loc.length()) return "Weiterleitung ohne Ziel";
      if (loc.startsWith("/")) {
        int p = url.indexOf('/', url.indexOf("://") + 3);
        url = (p > 0 ? url.substring(0, p) : url) + loc;
      } else {
        url = loc;
      }
      continue;
    }
    if (code != 200) {
      String e = code < 0 ? HTTPClient::errorToString(code) : ("HTTP " + String(code));
      http.end();
      return e;
    }
    Stream* s = http.getStreamPtr();
    int total = http.getSize();             // -1 = unbekannt
    int got = 0;
    uint32_t t0 = millis();
    char buf[512];
    String err;
    while (millis() - t0 < timeoutMs) {
      int a = s->available();
      if (a > 0) {
        int n = s->readBytes(buf, min(a, (int)sizeof(buf)));
        got += n;
        if (!sink(buf, n)) { err = "abgebrochen"; break; }
        if (total > 0 && got >= total) break;
      } else if (!client->connected() || (total > 0 && got >= total)) {
        break;
      } else {
        delay(5);
      }
    }
    http.end();
    if (!err.length() && !got) err = "leere Antwort";
    return err;
  }
  return "zu viele Weiterleitungen";
}

String httpGetBody(const String& url, String& body, size_t maxLen) {
  body = "";
  bool big = false;
  String e = httpGetStream(url, [&](const char* d, int n) {
    if (body.length() + n > maxLen) { big = true; return false; }
    body.concat(d, n);
    return true;
  });
  if (big) return "Antwort zu gross";
  return e;
}

bool BgFetch::start(const char* name, Work w, uint32_t stack) {
  if (running.load()) return false;
  work = w;
  ready.store(false);
  running.store(true);
  if (xTaskCreate(taskFn, name, stack, this, 1, nullptr) != pdPASS) {
    running.store(false);
    result = "kein Speicher fuer den Abruf";
    ready.store(true);
    return false;
  }
  return true;
}

bool BgFetch::poll(String& err) {
  if (!ready.load()) return false;
  err = result;
  result = "";
  work = nullptr;                           // Lambda mit allem, was sie festhaelt, freigeben
  ready.store(false);
  running.store(false);
  return true;
}

// vTaskDelete(nullptr) kehrt nicht zurueck: die Arbeit steckt in taskRun(), damit alle lokalen
// Objekte (Clients, Strings) vorher abgebaut sind.
void BgFetch::taskFn(void* arg) {
  ((BgFetch*)arg)->taskRun();
  vTaskDelete(nullptr);
}

void BgFetch::taskRun() {
  String r = work ? work() : String("");
  result = r;
  ready.store(true);
}
