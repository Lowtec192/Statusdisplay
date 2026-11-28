#include "../Statusdisplay/Statusdisplay.ino"
#include "../Statusdisplay/Web.cpp"
#include "HTTPClient.h"
#include "Preferences.h"
#include <iostream>
static void step(int ms) { for (int i = 0; i < ms / 5; i++) { loop(); delay(3); } }
int main() {
  WiFiClient::inbox = std::string("\x20\x02\x00\x00", 4); g_nvs["net/ssid"] = "Lowies Bude";
  setup(); step(3000);
  server.argv.clear(); server.find("/api/settings", HTTP_GET)->fn();
  JsonDocument d; deserializeJson(d, server.body); std::string o; serializeJson(d["info"], o); std::cout << o << "\n";
}
