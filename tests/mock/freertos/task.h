#pragma once
#include "FreeRTOS.h"
// Host: Task laeuft sofort synchron
// Wie auf dem ESP32: vTaskDelete(nullptr) kehrt nicht zurueck - lokale Objekte der Task-Funktion werden
// NICHT abgebaut. Nachgebildet mit longjmp, damit LeakSanitizer solche Lecks in den Tests findet.
#include <csetjmp>
inline std::jmp_buf& mockTaskJmp() { static std::jmp_buf b; return b; }
inline BaseType_t xTaskCreate(void (*fn)(void*), const char*, uint32_t, void* arg, int, TaskHandle_t*) {
  if (setjmp(mockTaskJmp()) == 0) fn(arg);
  return pdPASS;
}
inline void vTaskDelete(void* h) { if (!h) std::longjmp(mockTaskJmp(), 1); }
