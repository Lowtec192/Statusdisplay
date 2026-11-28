#pragma once
#include "FreeRTOS.h"
// Host: Task laeuft sofort synchron
inline BaseType_t xTaskCreate(void (*fn)(void*), const char*, uint32_t, void* arg, int, TaskHandle_t*) { fn(arg); return pdPASS; }
inline void vTaskDelete(void*) {}
