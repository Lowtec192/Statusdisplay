#pragma once
#include "WiFi.h"
class WiFiClientSecure : public WiFiClient { public: void setInsecure() {} void setCACert(const char* c) { caSet = c && *c; } bool caSet = false; };
