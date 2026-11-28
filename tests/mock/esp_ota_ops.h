#pragma once
#include <cstdint>
#include <cstring>
#include <string>
#include "esp_wifi.h"
typedef struct { uint32_t address; uint32_t size; } esp_partition_t;
extern std::string g_flashImage;              // "laufende Firmware" im Test
inline const esp_partition_t* esp_ota_get_running_partition() { static esp_partition_t p{0x10000, 0x1E0000}; return &p; }
inline esp_err_t esp_partition_read(const esp_partition_t*, size_t off, void* dst, size_t n) {
  if (off + n > g_flashImage.size()) return ESP_FAIL; memcpy(dst, g_flashImage.data() + off, n); return ESP_OK; }
