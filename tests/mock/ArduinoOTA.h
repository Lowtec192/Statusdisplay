#pragma once
#include "Arduino.h"
typedef int ota_error_t;
class ArduinoOTAClass { public:
  std::function<void()> s, e; std::function<void(unsigned, unsigned)> p; std::function<void(ota_error_t)> er;
  bool running = false, mdns = true; std::string pw; int handled = 0;
  void setHostname(const char*) {} void setPassword(const char* p) { pw = p; } void begin() { running = true; } void end() { running = false; } void handle() { handled++; }
  void setMdnsEnabled(bool b) { mdns = b; }
  void onStart(std::function<void()> f) { s = f; } void onEnd(std::function<void()> f) { e = f; }
  void onProgress(std::function<void(unsigned, unsigned)> f) { p = f; } void onError(std::function<void(ota_error_t)> f) { er = f; } };
extern ArduinoOTAClass ArduinoOTA;
