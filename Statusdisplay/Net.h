// Net.h - WLAN (mit Setup-Hotspot), NTP-Zeit und MQTT (nicht-blockierend aus loop() bedient)
#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <functional>

class Net {
public:
  // sub = Topic ohne Praefix, z.B. "svc/pv"
  typedef std::function<void(const String& sub, const String& payload)> MsgHandler;

  bool mqttEnabled = true;           // Slave im Verbund: kein MQTT
  void begin(MsgHandler h);
  void loop();
  bool wifiOk() const { return WiFi.status() == WL_CONNECTED; }
  bool mqttOk() { return mqtt.connected(); }
  void publish(const char* sub, const String& payload, bool retain = false);
  // nach dem Speichern der Einstellungen: Server-Zeiger auffrischen, bei geaenderten MQTT-Daten neu verbinden
  void settingsChanged(bool mqttChanged);

  // Setup-Hotspot: geht an, wenn 30 s kein WLAN (oder keins eingerichtet ist)
  bool apActive() const { return apOn; }
  bool everConnected() const { return everUp; }
  String apName() const { return apSsid; }
  String apPass() const;
  String setupText() const;          // Lauftext fuer das Display

  // WLAN-Suche fuer die Einstellungsseite (asynchron)
  void startScan();
  int scanState();                   // -1 = laeuft, -2 = keine, sonst Anzahl
  String scanJson();

private:
  WiFiClient tcp;
  PubSubClient mqtt{tcp};
  MsgHandler handler;
  bool wasUp = false;
  uint32_t wifiT = 0;
  uint32_t lostT = 0;                // seit wann kein WLAN
  uint32_t mqttRetry = 0;
  uint32_t mqttBackoff = 5000;
  bool wasMqtt = false;
  String base;
  bool apOn = false;
  String apSsid;
  uint32_t upSinceT = 0;
  bool everUp = false;

  void startWifi();
  void startAp();
  void stopAp();
  void connectMqtt();
};

// Zeit (lokal, via configTzTime)
bool timeValid();
bool localNow(struct tm& t);
