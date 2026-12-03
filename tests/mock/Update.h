#pragma once
#include "Arduino.h"
#define UPDATE_SIZE_UNKNOWN 0xFFFFFFFF
class UpdateClass { public: size_t written = 0; bool begun = false, ended = false, failEnd = false;
  bool begin(size_t) { begun = true; written = 0; aborted = false; ended = false; return true; }
  size_t write(uint8_t*, size_t n) { written += n; return n; }
  bool end(bool) { ended = !failEnd; return !failEnd; }
  void abort() { aborted = true; } bool aborted = false; const char* errorString() { return "Pruefsumme falsch"; } };
extern UpdateClass Update;
