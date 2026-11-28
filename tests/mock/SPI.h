#pragma once
#include "Arduino.h"
class SPISettings { public: SPISettings(uint32_t=0, uint8_t=0, uint8_t=0) {} };
class SPIClass { public:
  void begin(int8_t sck=-1,int8_t miso=-1,int8_t mosi=-1,int8_t ss=-1){}
  void beginTransaction(SPISettings){}
  void endTransaction(){}
  uint8_t transfer(uint8_t v);
};
extern SPIClass SPI;
