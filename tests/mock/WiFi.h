#pragma once
#include "Arduino.h"
#include "Client.h"
#include "IPAddress.h"
#define WL_CONNECTED 3
#define WIFI_STA 1
#define WIFI_AP_STA 3
#define WIFI_SCAN_RUNNING -1
#define WIFI_AUTH_OPEN 0
// Fake-TCP-Client: liefert Daten aus einem Puffer (fuer MQTT/HTTP-Tests)
class WiFiClient : public Client {
public:
  static std::string inbox;      // vom "Server" kommende Bytes
  static std::string outbox;     // gesendete Bytes
  static bool up;
  bool open = false;             // diese Verbindung offen (stop() schliesst sie)
  int connect(IPAddress, uint16_t) override { open = up; return up; }
  static std::string lastHost;   // zuletzt angefragter Server
  int connect(const char* h, uint16_t) override { lastHost = h; open = up; return up; }
  size_t write(uint8_t c) override { outbox += (char)c; return 1; }
  size_t write(const uint8_t* b, size_t n) override { outbox.append((const char*)b, n); return n; }
  int available() override { return inbox.size(); }
  int read() override { if (inbox.empty()) return -1; int c = (uint8_t)inbox[0]; inbox.erase(0, 1); return c; }
  int read(uint8_t* b, size_t n) override { size_t k = std::min(n, inbox.size()); memcpy(b, inbox.data(), k); inbox.erase(0, k); return k; }
  int peek() override { return inbox.empty() ? -1 : (uint8_t)inbox[0]; }
  void flush() override {}
  void stop() override { open = false; }
  uint8_t connected() override { return up && open; }
  operator bool() override { return up; }
  void setTimeout(uint32_t) {}
};
class WiFiClass {
public:
  int st = WL_CONNECTED;
  int status() { return st; }
  void mode(int) {}
  void setHostname(const char*) {}
  void setSleep(bool) {}
  void setAutoReconnect(bool) {}
  void disconnect() {}
  void macAddress(uint8_t* m) { for (int i = 0; i < 6; i++) m[i] = i; }
  IPAddress localIP() { return IPAddress(192, 168, 1, 50); }
  IPAddress broadcastIP() { return IPAddress(192, 168, 1, 255); }
  int RSSI() { return -58; }
  int RSSI(int i) { return -40 - i * 7; }
  String SSID() { return String(joined.c_str()); }
  String SSID(int i) { const char* n[] = {"Lowies Bude", "Nachbar", "Lowies Bude", "FRITZ!Box 7590"}; return n[i]; }
  int encryptionType(int i) { return i == 1 ? WIFI_AUTH_OPEN : 3; }
  int channel() { return 6; }
  String macAddress() { return "AA:BB:CC:00:12:34"; }
  // Hotspot
  bool ap = false; int apClients = 0; std::string apName, apPw, joined = "Lowies Bude";
  bool softAP(const char* n, const char* p) { ap = true; apName = n; apPw = p ? p : ""; return true; }
  bool softAPdisconnect(bool) { ap = false; return true; }
  int softAPgetStationNum() { return apClients; }
  IPAddress softAPIP() { return IPAddress(192, 168, 4, 1); }
  // Scan
  int scanState = -2; int scanNetworks(bool) { scanState = 4; return -1; } int scanComplete() { return scanState; } void scanDelete() {}
  std::string beganWith; void begin(const char* s, const char* p, int = 0) { beganWith = s; }
};
extern WiFiClass WiFi;
