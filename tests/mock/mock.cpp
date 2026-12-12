#include "Arduino.h"
#include "SPI.h"
#include "WiFi.h"
#include "HTTPClient.h"
#include "Preferences.h"
#include <cstdarg>
uint32_t g_millis = 1000;
HardwareSerial Serial;
WiFiClass WiFi;
std::string WiFiClient::inbox, WiFiClient::outbox, WiFiClient::lastHost;
bool WiFiClient::up = true;
std::map<std::string, FakeResp> g_http;
std::map<std::string, std::string> g_httpHdr;
std::map<std::string, int> g_httpGets;
std::map<std::string, std::string> g_nvs;
std::map<std::string, uint8_t> g_nvsType;
#include "esp_now.h"
std::vector<AirPkt> g_air;
uint8_t g_nowSelf[6] = {0x24, 0x58, 0x7C, 0xA1, 0xB2, 0xC3};
std::set<std::string> g_nowPeers;
esp_now_recv_cb_t g_nowRecv = nullptr;
int g_nowInit = 0;
bool g_nowFail = false;
#include "esp_ota_ops.h"
std::string g_flashImage;
int g_bootPin = 1;
size_t g_largestBlock = 90000;
uint32_t g_freeHeap = 234567;
std::map<int, int> g_pinIn;
#include "WiFiUdp.h"
std::vector<UdpPkt> g_udpOut;
std::deque<UdpPkt> g_udpIn;
int g_udpBegins = 0;
std::string g_udpGroup;
std::vector<ToneEv> g_tones; uint32_t g_ledcF = 0;
int g_ledcPin = -1;
bool ledcAttach(uint8_t p, uint32_t f, uint8_t) { g_ledcF = f; g_ledcPin = p; return true; }
bool ledcDetach(uint8_t p) { if (g_ledcPin == p) g_ledcPin = -1; return true; }
bool ledcWrite(uint8_t, uint32_t duty) { g_tones.push_back({millis(), duty ? g_ledcF : 0, duty}); return true; }
uint32_t ledcChangeFrequency(uint8_t, uint32_t f, uint8_t) { g_ledcF = f; return f; }
uint32_t EspClass::getSketchSize() { return g_flashImage.size(); }
#include "Wire.h"
std::map<uint8_t, I2CDev> g_i2c;
TwoWire Wire;
size_t Print::printf(const char* f, ...) { char b[512]; va_list a; va_start(a, f); int n = vsnprintf(b, sizeof b, f, a); va_end(a); return print(b), n; }
// SPI: MAX7219-Kette nachbilden -> Bild rekonstruieren
SPIClass SPI;
int g_cs = 1; std::string g_spi; uint8_t g_reg[64][8]; int g_int = -1; int g_nmod = 12;
void pinMode(uint8_t, uint8_t) {}
int g_watchPin = -1; std::vector<std::pair<uint32_t, uint8_t>> g_pinEv;   // Test: Summer-Pin beobachten
void digitalWrite(uint8_t pin, uint8_t v) {
  if (pin == g_watchPin) { g_pinEv.push_back({millis(), v}); return; }
  if (v == HIGH && g_cs == LOW) {
    int n = g_spi.size() / 2;
    for (int i = 0; i < n; i++) { uint8_t r = g_spi[2*i], d = g_spi[2*i+1];
      if (r >= 1 && r <= 8) g_reg[i][r-1] = d; else if (r == 0x0A) g_int = d; }
    g_spi.clear();
  }
  g_cs = v;
}
uint8_t SPIClass::transfer(uint8_t v) { g_spi += (char)v; return 0; }
std::string screenAscii() { std::string o; for (int y = 0; y < 8; y++) { for (int m = 0; m < g_nmod; m++) for (int x = 0; x < 8; x++) o += (g_reg[m][y] & (0x80 >> x)) ? '#' : '.'; o += '\n'; } return o; }
#include "Update.h"
#include "ArduinoOTA.h"
#include "ESPmDNS.h"
UpdateClass Update; ArduinoOTAClass ArduinoOTA; MDNSResponder MDNS; EspClass ESP;
