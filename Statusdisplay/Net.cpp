// Net.cpp
#include "Net.h"
#include "config.h"
#include "Settings.h"
#include <DNSServer.h>
#include "Json.h"
#include <time.h>

static DNSServer dns;                 // Captive Portal: alle Namen -> 192.168.4.1
static const uint32_t AP_AFTER_MS = 30000;

static bool wifiConfigured() {
  return settings.ssid.length() > 0 && settings.ssid != "DeinWLAN";   // Platzhalter aus config.h
}

void Net::begin(MsgHandler h) {
  handler = h;
  base = settings.mqttBase;
  uint8_t mac[6];
  WiFi.macAddress(mac);
  char ap[40];
  snprintf(ap, sizeof ap, "Statusdisplay-Setup-%02X%02X", mac[4], mac[5]);
  apSsid = ap;

  WiFi.setHostname(settings.host.c_str());    // muss vor WiFi.mode() stehen
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);                       // kein Powersave -> stabileres MQTT
  WiFi.setAutoReconnect(true);
  configTzTime(TIMEZONE, NTP_HOST);           // SNTP laeuft danach selbststaendig
  mqtt.setServer(settings.mqttHost.c_str(), settings.mqttPort);
  mqtt.setBufferSize(1024);                   // laengere Lauftexte / JSON
  mqtt.setKeepAlive(60);
  mqtt.setSocketTimeout(5);
  mqtt.setCallback([this](char* topic, uint8_t* payload, unsigned int len) {
    String t(topic);
    if (!t.startsWith(base + "/")) return;
    String p;
    p.reserve(len);
    for (unsigned int i = 0; i < len; i++) p += (char)payload[i];
    if (handler) handler(t.substring(base.length() + 1), p);
  });
  lostT = millis();
  if (!wifiConfigured()) startAp();            // noch nicht eingerichtet
  else startWifi();
}

String Net::apPass() const {
  // Web-Passwort als Hotspot-Passwort, wenn lang genug (WPA2 braucht >= 8 Zeichen), sonst offen
  return settings.webPass.length() >= 8 ? settings.webPass : String("");
}

String Net::setupText() const {
  String s = "WLAN-Setup: mit \"" + apSsid + "\" verbinden";
  if (apPass().length()) s += ", Passwort " + apPass();
  s += ", dann http://192.168.4.1";
  return s;
}

void Net::startWifi() {
  if (!wifiConfigured()) return;
  if (apOn && WiFi.softAPgetStationNum() > 0) {   // jemand richtet gerade ein -> Kanal nicht wechseln
    wifiT = millis();
    return;
  }
  Serial.printf("[net] WLAN verbinde mit %s\n", settings.ssid.c_str());
  WiFi.disconnect();
  WiFi.begin(settings.ssid.c_str(), settings.pass.c_str());
  wifiT = millis();
}

void Net::startAp() {
  if (apOn) return;
  apOn = true;
  WiFi.mode(WIFI_AP_STA);
  String pw = apPass();
  WiFi.softAP(apSsid.c_str(), pw.length() ? pw.c_str() : nullptr);
  dns.setErrorReplyCode(DNSReplyCode::NoError);
  dns.start(53, "*", WiFi.softAPIP());
  Serial.printf("[net] Setup-Hotspot \"%s\" an, http://%s\n", apSsid.c_str(), WiFi.softAPIP().toString().c_str());
}

void Net::stopAp() {
  if (!apOn) return;
  dns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  apOn = false;
  Serial.println("[net] Setup-Hotspot aus");
}

void Net::loop() {
  uint32_t now = millis();
  if (apOn) dns.processNextRequest();
  if (!wifiOk()) {
    if (wasUp) {
      Serial.println("[net] WLAN verloren");
      wasUp = false;
      lostT = now;
    }
    if (!apOn && now - lostT > AP_AFTER_MS) startAp();
    if (now - wifiT > 20000) startWifi();
    return;
  }
  if (!wasUp) {
    wasUp = true;
    everUp = true;
    upSinceT = now;
    Serial.printf("[net] WLAN ok, IP %s\n", WiFi.localIP().toString().c_str());
    mqttRetry = now;
  }
  // Hotspot wieder aus, wenn das WLAN 30 s stabil laeuft und niemand mehr am Hotspot haengt
  if (apOn && now - upSinceT > 30000 && WiFi.softAPgetStationNum() == 0) stopAp();
  if (!mqttEnabled) return;
  if (!mqtt.connected()) {
    if (wasMqtt) {
      Serial.println("[net] MQTT getrennt");
      wasMqtt = false;
      mqttRetry = now + 2000;
    }
    if ((int32_t)(now - mqttRetry) >= 0) connectMqtt();
    return;
  }
  mqtt.loop();
}

void Net::connectMqtt() {
  char cid[48];
  uint8_t mac[6];
  WiFi.macAddress(mac);
  snprintf(cid, sizeof(cid), "%s-%02x%02x%02x", settings.host.c_str(), mac[3], mac[4], mac[5]);
  String will = base + "/status";
  const char* user = settings.mqttUser.length() ? settings.mqttUser.c_str() : nullptr;
  const char* pass = settings.mqttPass.length() ? settings.mqttPass.c_str() : nullptr;
  if (mqtt.connect(cid, user, pass, will.c_str(), 0, true, "offline")) {
    Serial.println("[net] MQTT verbunden");
    mqtt.subscribe((base + "/svc/+").c_str());
    mqtt.subscribe((base + "/text").c_str());
    mqtt.subscribe((base + "/cmd/+").c_str());
    mqtt.publish(will.c_str(), "online", true);
    String info = "{\"ip\":\"" + WiFi.localIP().toString() + "\",\"host\":\"" + settings.host + "\"}";
    mqtt.publish((base + "/info").c_str(), info.c_str(), true);
    wasMqtt = true;
    mqttBackoff = 5000;
  } else {
    Serial.printf("[net] MQTT connect fehlgeschlagen (rc=%d), neuer Versuch in %lus\n",
                  mqtt.state(), (unsigned long)(mqttBackoff / 1000));
    mqttRetry = millis() + mqttBackoff;
    mqttBackoff = min<uint32_t>(mqttBackoff * 2, 60000);
  }
}

void Net::settingsChanged(bool mqttChanged) {
  if (mqttChanged && mqtt.connected()) {
    mqtt.publish((base + "/status").c_str(), "offline", true);   // alter Praefix: sauber abmelden
    mqtt.disconnect();
  }
  base = settings.mqttBase;
  mqtt.setServer(settings.mqttHost.c_str(), settings.mqttPort);  // PubSubClient merkt sich nur den Zeiger
  if (mqttChanged) {
    wasMqtt = false;
    mqttBackoff = 5000;
    mqttRetry = millis();
    Serial.println("[net] MQTT-Einstellungen neu, verbinde neu");
  }
}

void Net::publish(const char* sub, const String& payload, bool retain) {
  if (!mqtt.connected()) return;
  mqtt.publish((base + "/" + sub).c_str(), payload.c_str(), retain);
}

// ------------------------------------------------------------- WLAN-Suche
void Net::startScan() {
  if (WiFi.scanComplete() == WIFI_SCAN_RUNNING) return;
  WiFi.scanDelete();
  WiFi.scanNetworks(true);                    // asynchron
}

int Net::scanState() {
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_RUNNING) return -1;
  return n < 0 ? -2 : n;
}

String Net::scanJson() {
  JsonDocument doc;
  int n = WiFi.scanComplete();
  doc["running"] = (n == WIFI_SCAN_RUNNING);
  JsonArray a = doc["nets"].to<JsonArray>();
  for (int i = 0; i < n; i++) {
    String s = WiFi.SSID(i);
    if (!s.length()) continue;
    bool dup = false;                         // gleiche SSID (mehrere APs) nur einmal, staerkster zuerst
    for (JsonObject o : a) if (s == (const char*)o["ssid"]) { dup = true; if (WiFi.RSSI(i) > (int)o["rssi"]) o["rssi"] = WiFi.RSSI(i); }
    if (dup) continue;
    JsonObject o = a.add<JsonObject>();
    o["ssid"] = s;
    o["rssi"] = WiFi.RSSI(i);
    o["open"] = WiFi.encryptionType(i) == WIFI_AUTH_OPEN;
  }
  String out;
  serializeJson(doc, out);
  return out;
}

// ------------------------------------------------------------- Zeit
bool timeValid() {
  return time(nullptr) > 1700000000;     // nach Nov. 2023 -> NTP hat gesetzt
}

bool localNow(struct tm& t) {
  if (!timeValid()) return false;
  time_t now = time(nullptr);
  localtime_r(&now, &t);
  return true;
}
