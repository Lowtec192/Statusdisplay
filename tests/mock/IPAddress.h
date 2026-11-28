#pragma once
#include "Arduino.h"
class IPAddress { public: uint8_t a[4]={0}; IPAddress(){} IPAddress(uint8_t x,uint8_t y,uint8_t z,uint8_t w){a[0]=x;a[1]=y;a[2]=z;a[3]=w;} uint8_t operator[](int i) const { return a[i]; } String toString() const { char b[20]; snprintf(b,20,"%d.%d.%d.%d",a[0],a[1],a[2],a[3]); return b; } };
