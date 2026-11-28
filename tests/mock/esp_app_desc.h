#pragma once
#include <cstdint>
typedef struct { uint8_t app_elf_sha256[32]; } esp_app_desc_t;
inline const esp_app_desc_t* esp_app_get_description() { static esp_app_desc_t d{{0x3f, 0x9a, 0x01, 0xc4}}; return &d; }
