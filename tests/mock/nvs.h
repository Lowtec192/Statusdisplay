#pragma once
// Attrappe fuer ESP-IDF nvs.h auf Basis von g_nvs ("ns/key" -> Wert als Text bzw. Bytes) und g_nvsType
#include <map>
#include <string>
#include <vector>
#include <cstring>
#include <cstdlib>
#include <cstdint>
#include "esp_wifi.h"   // esp_err_t, ESP_OK
extern std::map<std::string, std::string> g_nvs;
extern std::map<std::string, uint8_t> g_nvsType;
typedef uint32_t nvs_handle_t;
typedef enum { NVS_READONLY, NVS_READWRITE } nvs_open_mode_t;
typedef enum { NVS_TYPE_U8 = 0x01, NVS_TYPE_I8 = 0x11, NVS_TYPE_U16 = 0x02, NVS_TYPE_I16 = 0x12, NVS_TYPE_U32 = 0x04, NVS_TYPE_I32 = 0x14,
               NVS_TYPE_U64 = 0x08, NVS_TYPE_I64 = 0x18, NVS_TYPE_STR = 0x21, NVS_TYPE_BLOB = 0x42, NVS_TYPE_ANY = 0xff } nvs_type_t;
#ifndef ESP_ERR_NVS_NOT_FOUND
#define ESP_ERR_NVS_NOT_FOUND 0x1102
#endif
#define ESP_ERR_NVS_INVALID_LENGTH 0x110c
typedef struct { char namespace_name[16]; char key[16]; nvs_type_t type; } nvs_entry_info_t;
struct MockNvsIt { std::vector<nvs_entry_info_t> v; size_t i = 0; };
typedef MockNvsIt* nvs_iterator_t;
inline std::vector<std::string>& mockNvsHandles() { static std::vector<std::string> h; return h; }
inline esp_err_t nvs_open(const char* ns, nvs_open_mode_t, nvs_handle_t* h) { mockNvsHandles().push_back(ns); *h = mockNvsHandles().size(); return ESP_OK; }
inline void nvs_close(nvs_handle_t) {}
inline esp_err_t nvs_commit(nvs_handle_t) { return ESP_OK; }
inline std::string mockNvsKey(nvs_handle_t h, const char* k) { return mockNvsHandles()[h - 1] + "/" + k; }
inline esp_err_t nvs_erase_all(nvs_handle_t h) {
  std::string pre = mockNvsHandles()[h - 1] + "/";
  for (auto it = g_nvs.begin(); it != g_nvs.end();) { if (it->first.rfind(pre, 0) == 0) { g_nvsType.erase(it->first); it = g_nvs.erase(it); } else ++it; }
  return ESP_OK;
}
template <typename T> inline esp_err_t mockNvsGetInt(nvs_handle_t h, const char* k, T* v) {
  auto it = g_nvs.find(mockNvsKey(h, k)); if (it == g_nvs.end()) return ESP_ERR_NVS_NOT_FOUND; *v = (T)strtoll(it->second.c_str(), nullptr, 10); return ESP_OK;
}
template <typename T> inline esp_err_t mockNvsSetInt(nvs_handle_t h, const char* k, T v, uint8_t t) { g_nvs[mockNvsKey(h, k)] = std::to_string((long long)v); g_nvsType[mockNvsKey(h, k)] = t; return ESP_OK; }
inline esp_err_t nvs_get_u8(nvs_handle_t h, const char* k, uint8_t* v) { return mockNvsGetInt(h, k, v); }
inline esp_err_t nvs_get_i8(nvs_handle_t h, const char* k, int8_t* v) { return mockNvsGetInt(h, k, v); }
inline esp_err_t nvs_get_u16(nvs_handle_t h, const char* k, uint16_t* v) { return mockNvsGetInt(h, k, v); }
inline esp_err_t nvs_get_i16(nvs_handle_t h, const char* k, int16_t* v) { return mockNvsGetInt(h, k, v); }
inline esp_err_t nvs_get_u32(nvs_handle_t h, const char* k, uint32_t* v) { return mockNvsGetInt(h, k, v); }
inline esp_err_t nvs_get_i32(nvs_handle_t h, const char* k, int32_t* v) { return mockNvsGetInt(h, k, v); }
inline esp_err_t nvs_get_u64(nvs_handle_t h, const char* k, uint64_t* v) { return mockNvsGetInt(h, k, v); }
inline esp_err_t nvs_get_i64(nvs_handle_t h, const char* k, int64_t* v) { return mockNvsGetInt(h, k, v); }
inline esp_err_t nvs_set_u8(nvs_handle_t h, const char* k, uint8_t v) { return mockNvsSetInt(h, k, v, 0x01); }
inline esp_err_t nvs_set_i8(nvs_handle_t h, const char* k, int8_t v) { return mockNvsSetInt(h, k, v, 0x11); }
inline esp_err_t nvs_set_u16(nvs_handle_t h, const char* k, uint16_t v) { return mockNvsSetInt(h, k, v, 0x02); }
inline esp_err_t nvs_set_i16(nvs_handle_t h, const char* k, int16_t v) { return mockNvsSetInt(h, k, v, 0x12); }
inline esp_err_t nvs_set_u32(nvs_handle_t h, const char* k, uint32_t v) { return mockNvsSetInt(h, k, v, 0x04); }
inline esp_err_t nvs_set_i32(nvs_handle_t h, const char* k, int32_t v) { return mockNvsSetInt(h, k, v, 0x14); }
inline esp_err_t nvs_set_u64(nvs_handle_t h, const char* k, uint64_t v) { return mockNvsSetInt(h, k, v, 0x08); }
inline esp_err_t nvs_set_i64(nvs_handle_t h, const char* k, int64_t v) { return mockNvsSetInt(h, k, v, 0x18); }
inline esp_err_t nvs_get_str(nvs_handle_t h, const char* k, char* out, size_t* len) {
  auto it = g_nvs.find(mockNvsKey(h, k)); if (it == g_nvs.end()) return ESP_ERR_NVS_NOT_FOUND;
  if (!out) { *len = it->second.size() + 1; return ESP_OK; }
  if (*len < it->second.size() + 1) return ESP_ERR_NVS_INVALID_LENGTH;
  memcpy(out, it->second.c_str(), it->second.size() + 1); *len = it->second.size() + 1; return ESP_OK;
}
inline esp_err_t nvs_get_blob(nvs_handle_t h, const char* k, void* out, size_t* len) {
  auto it = g_nvs.find(mockNvsKey(h, k)); if (it == g_nvs.end()) return ESP_ERR_NVS_NOT_FOUND;
  if (!out) { *len = it->second.size(); return ESP_OK; }
  if (*len < it->second.size()) return ESP_ERR_NVS_INVALID_LENGTH;
  memcpy(out, it->second.data(), it->second.size()); *len = it->second.size(); return ESP_OK;
}
inline esp_err_t nvs_set_str(nvs_handle_t h, const char* k, const char* v) { g_nvs[mockNvsKey(h, k)] = v; g_nvsType[mockNvsKey(h, k)] = 0x21; return ESP_OK; }
inline esp_err_t nvs_set_blob(nvs_handle_t h, const char* k, const void* v, size_t n) { g_nvs[mockNvsKey(h, k)] = std::string((const char*)v, n); g_nvsType[mockNvsKey(h, k)] = 0x42; return ESP_OK; }
// Iterator (IDF 5: Ausgabe-Parameter)
inline esp_err_t nvs_entry_find(const char*, const char* ns, nvs_type_t, nvs_iterator_t* out) {
  auto* it = new MockNvsIt; std::string pre = std::string(ns) + "/";
  for (auto& kv : g_nvs) if (kv.first.rfind(pre, 0) == 0) {
    nvs_entry_info_t e{}; strncpy(e.namespace_name, ns, 15); strncpy(e.key, kv.first.c_str() + pre.size(), 15);
    auto t = g_nvsType.find(kv.first); e.type = t == g_nvsType.end() ? NVS_TYPE_STR : (nvs_type_t)t->second; it->v.push_back(e);
  }
  if (it->v.empty()) { delete it; *out = nullptr; return ESP_ERR_NVS_NOT_FOUND; }
  *out = it; return ESP_OK;
}
inline esp_err_t nvs_entry_next(nvs_iterator_t* it) { if (++(*it)->i >= (*it)->v.size()) { delete *it; *it = nullptr; return ESP_ERR_NVS_NOT_FOUND; } return ESP_OK; }
inline esp_err_t nvs_entry_info(const nvs_iterator_t it, nvs_entry_info_t* out) { *out = it->v[it->i]; return ESP_OK; }
inline void nvs_release_iterator(nvs_iterator_t it) { delete it; }
