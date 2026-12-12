#pragma once
// Attrappe WiFiUDP: gesendete Pakete landen in g_udpOut, Empfang aus g_udpIn
#include "Arduino.h"
#include "IPAddress.h"
#include <deque>
#include <vector>
struct UdpPkt { IPAddress ip; uint16_t port; std::string data; };
extern std::vector<UdpPkt> g_udpOut;
extern std::deque<UdpPkt> g_udpIn;      // ip = Absender
extern int g_udpBegins;                  // wie oft begin/beginMulticast
extern std::string g_udpGroup;           // zuletzt beigetretene Multicast-Gruppe ("" = Broadcast/Unicast)
class WiFiUDP {
public:
  bool open = false;
  UdpPkt cur, tx;
  size_t pos = 0;
  uint8_t begin(uint16_t port) { open = true; g_udpBegins++; g_udpGroup = ""; (void)port; return 1; }
  uint8_t beginMulticast(IPAddress ip, uint16_t port) { open = true; g_udpBegins++; g_udpGroup = ip.toString().c_str(); (void)port; return 1; }
  void stop() { open = false; }
  int parsePacket() { if (!open || g_udpIn.empty()) return 0; cur = g_udpIn.front(); g_udpIn.pop_front(); pos = 0; return cur.data.size(); }
  int read(uint8_t* b, size_t n) { size_t k = std::min(n, cur.data.size() - pos); memcpy(b, cur.data.data() + pos, k); pos += k; return k; }
  int read(char* b, size_t n) { return read((uint8_t*)b, n); }
  IPAddress remoteIP() { return cur.ip; }
  int beginPacket(IPAddress ip, uint16_t port) { tx = UdpPkt{ip, port, ""}; return 1; }
  size_t write(const uint8_t* b, size_t n) { tx.data.append((const char*)b, n); return n; }
  int endPacket() { g_udpOut.push_back(tx); return 1; }
};
