#pragma once
#include "Arduino.h"
#include <map>
extern std::map<std::string, std::string> g_nvs;
extern std::map<std::string, uint8_t> g_nvsType;   // NVS-Typ je Schluessel (nvs.h), fehlt = Text
class Preferences { std::string ns; public:
  bool begin(const char* n, bool ro) { ns = n; if (!ro) return true; for (auto& kv : g_nvs) if (kv.first.rfind(ns + "/", 0) == 0) return true; return false; } void end() {}
  String getString(const char* k, const String& d) { auto it = g_nvs.find(ns + "/" + k); return it == g_nvs.end() ? d : String(it->second.c_str()); }
  bool getBool(const char* k, bool d) { auto it = g_nvs.find(ns + "/" + k); return it == g_nvs.end() ? d : it->second == "1"; }
  size_t putBool(const char* k, bool v) { g_nvsType[ns + "/" + k] = 0x01; g_nvs[ns + "/" + k] = v ? "1" : "0"; return 1; }
  uint16_t getUShort(const char* k, uint16_t d) { auto it = g_nvs.find(ns + "/" + k); return it == g_nvs.end() ? d : atoi(it->second.c_str()); }
  int16_t getShort(const char* k, int16_t d) { auto it = g_nvs.find(ns + "/" + k); return it == g_nvs.end() ? d : atoi(it->second.c_str()); }
  size_t putShort(const char* k, int16_t v) { g_nvsType[ns + "/" + k] = 0x12; g_nvs[ns + "/" + k] = std::to_string(v); return 2; }
  uint8_t getUChar(const char* k, uint8_t d) { auto it = g_nvs.find(ns + "/" + k); return it == g_nvs.end() ? d : atoi(it->second.c_str()); }
  int8_t getChar(const char* k, int8_t d) { auto it = g_nvs.find(ns + "/" + k); return it == g_nvs.end() ? d : atoi(it->second.c_str()); }
  size_t putChar(const char* k, int8_t v) { g_nvsType[ns + "/" + k] = 0x11; g_nvs[ns + "/" + k] = std::to_string(v); return 1; }
  size_t putUChar(const char* k, uint8_t v) { g_nvsType[ns + "/" + k] = 0x01; g_nvs[ns + "/" + k] = std::to_string(v); return 1; }
  size_t putUShort(const char* k, uint16_t v) { g_nvsType[ns + "/" + k] = 0x02; g_nvs[ns + "/" + k] = std::to_string(v); return 2; }
  size_t getBytesLength(const char* k) { auto it = g_nvs.find(ns + "/" + k); return it == g_nvs.end() ? 0 : it->second.size(); }
  size_t getBytes(const char* k, void* buf, size_t n) { auto it = g_nvs.find(ns + "/" + k); if (it == g_nvs.end()) return 0; size_t m = std::min(n, it->second.size()); memcpy(buf, it->second.data(), m); return m; }
  size_t putBytes(const char* k, const void* b, size_t n) { g_nvsType[ns + "/" + k] = 0x42; g_nvs[ns + "/" + k] = std::string((const char*)b, n); return n; }
  bool remove(const char* k) { g_nvsType.erase(ns + "/" + k); return g_nvs.erase(ns + "/" + k) > 0; }
  size_t putString(const char* k, const String& v) { g_nvsType[ns + "/" + k] = 0x21; g_nvs[ns + "/" + k] = v.c_str(); return v.length(); } };
