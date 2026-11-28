#pragma once
#include <cstdint>
#include <cstring>
#include "esp_wifi.h"
typedef enum { ESP_MAC_WIFI_STA = 0 } esp_mac_type_t;
extern uint8_t g_nowSelf[6];
inline esp_err_t esp_read_mac(uint8_t* m, esp_mac_type_t) { memcpy(m, g_nowSelf, 6); return ESP_OK; }
