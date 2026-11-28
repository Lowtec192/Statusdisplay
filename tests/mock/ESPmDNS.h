#pragma once
#include <string>
#include <cstdint>
struct MDNSResponder { bool up = false; int arduino = -1;   // -1 = kein Arduino-Dienst, sonst 0/1 = mit Passwort
  bool begin(const char*) { up = true; return true; } void end() { up = false; }
  void addService(const char*, const char*, int) {}
  std::string txt; void addServiceTxt(const char*, const char*, const char* k, const char* v) { txt += std::string(k) + "=" + v + ";"; }
  void enableArduino(uint16_t = 3232, bool auth = false) { arduino = auth; } void disableArduino() { arduino = -1; } };
extern MDNSResponder MDNS;
