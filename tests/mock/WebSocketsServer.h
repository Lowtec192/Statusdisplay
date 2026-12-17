// Attrappe fuer WebSocketsServer (Bibliothek "WebSockets" von Markus Sattler): Tests rufen die
// Ereignis-Funktion selbst auf und lesen, was gesendet wurde.
#pragma once
#include "Arduino.h"
#include <functional>
#include <string>
#include <vector>

#define WEBSOCKETS_SERVER_CLIENT_MAX 5

typedef enum {
  WStype_ERROR,
  WStype_DISCONNECTED,
  WStype_CONNECTED,
  WStype_TEXT,
  WStype_BIN,
  WStype_FRAGMENT_TEXT_START,
  WStype_FRAGMENT_BIN_START,
  WStype_FRAGMENT,
  WStype_FRAGMENT_FIN,
  WStype_PING,
  WStype_PONG,
} WStype_t;

struct WsSent { int num; std::string data; };
inline std::vector<WsSent> g_wsOut;            // alles Gesendete
inline std::vector<int> g_wsKicked;            // getrennte Clients
inline uint16_t g_wsPort = 0;
inline int g_wsLoops = 0;

class WebSocketsServer {
public:
  typedef std::function<void(uint8_t num, WStype_t type, uint8_t* payload, size_t length)> WebSocketServerEvent;
  explicit WebSocketsServer(uint16_t port) { g_wsPort = port; }
  void begin() {}
  void onEvent(WebSocketServerEvent cb) { ev = cb; }
  void enableHeartbeat(uint32_t, uint32_t, uint8_t) {}
  void loop() { g_wsLoops++; }
  bool sendTXT(uint8_t num, const char* p, size_t len) { g_wsOut.push_back({num, std::string(p, len)}); return true; }
  bool sendTXT(uint8_t num, const char* p) { return sendTXT(num, p, strlen(p)); }
  bool sendTXT(uint8_t num, const String& s) { return sendTXT(num, s.c_str(), s.length()); }
  void disconnect(uint8_t num) { g_wsKicked.push_back(num); }
  WebSocketServerEvent ev;
};
