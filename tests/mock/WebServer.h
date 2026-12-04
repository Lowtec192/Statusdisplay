#pragma once
#include "Arduino.h"
#include <map>
#include <vector>
enum HTTPMethod { HTTP_ANY, HTTP_GET, HTTP_POST, HTTP_OPTIONS };
enum HTTPAuthMethod { BASIC_AUTH, DIGEST_AUTH };
enum HTTPUploadStatus { UPLOAD_FILE_START, UPLOAD_FILE_WRITE, UPLOAD_FILE_END, UPLOAD_FILE_ABORTED };
struct HTTPUpload { HTTPUploadStatus status; String filename; size_t totalSize = 0; size_t currentSize = 0; uint8_t buf[1436]; };
typedef std::function<void()> THandlerFunction;
class WebServer {
public:
  struct Route { std::string path; HTTPMethod m; THandlerFunction fn, ufn; };
  std::vector<Route> routes; THandlerFunction nf;
  // aktuelle Anfrage
  std::map<std::string, std::string> argv; bool authOk = true; size_t clen = 0; HTTPUpload up;
  int code = 0; std::string ctype, body; bool authRequested = false;
  WebServer(int) {}
  void on(const char* p, HTTPMethod m, THandlerFunction f) { routes.push_back({p, m, f, nullptr}); }
  void on(const char* p, HTTPMethod m, THandlerFunction f, THandlerFunction u) { routes.push_back({p, m, f, u}); }
  void onNotFound(THandlerFunction f) { nf = f; }
  int stopped = 0; void stop() { stopped++; }
  void begin() {}
  std::function<void()> inLoop;          // Test: Anfrage, die erst im naechsten loop()/handleClient() bearbeitet wird
  void enableDelay(bool v) { delayOn = v; }
  bool delayOn = true;                   // Test: Webserver darf in handleClient() nicht warten
  void handleClient() { if (inLoop) { auto f = inLoop; inLoop = nullptr; f(); } }
  bool hasArg(const char* n) { return argv.count(n); }
  std::vector<std::pair<std::string,std::string>> order;   // Reihenfolge fuer args()/argName()
  std::string curUri; HTTPMethod curMethod = HTTP_GET; std::map<std::string,std::string> reqHdrs; bool cors = false;
  String uri() const { return String(curUri.c_str()); }
  HTTPMethod method() const { return curMethod; }
  int args() { order.assign(argv.begin(), argv.end()); return order.size(); }
  String argName(int i) { order.assign(argv.begin(), argv.end()); return String(order[i].first.c_str()); }
  String arg(int i) { order.assign(argv.begin(), argv.end()); return String(order[i].second.c_str()); }
  String header(const char* n) { auto it = reqHdrs.find(n); return it == reqHdrs.end() ? String("") : String(it->second.c_str()); }
  void collectHeaders(const char**, size_t) {}
  void enableCORS(bool v = true) { cors = v; }
  String arg(const char* n) { return String(argv[n].c_str()); }
  std::string authUser, authPass;   // was die Firmware erwartet
  bool authenticate(const char* u, const char* p) { authUser = u; authPass = p; return authOk; }
  void requestAuthentication(HTTPAuthMethod, const char*) { authRequested = true; code = 401; }
  void send(int c, const char* t, const String& b) { code = c; ctype = t; body = b.c_str(); }
  void send(int c, const char* t, const char* b) { code = c; ctype = t; body = b; }
  void send_P(int c, const char* t, const char* b) { send(c, t, b); }
  void send_P(int c, const char* t, const char* b, size_t n) { code = c; ctype = t; body.assign(b, n); }
  size_t contentLen = 0; void setContentLength(size_t n) { contentLen = n; }
  void sendContent(const char* b, size_t n) { body.append(b, n); }
  std::map<std::string,std::string> hdrs; void sendHeader(const char* k, const char* v, bool = false) { hdrs[k] = v; }
  HTTPUpload& upload() { return up; }
  size_t clientContentLength() { return clen; }
  // Test-Helfer
  Route* find(const std::string& p, HTTPMethod m) { for (auto& r : routes) if (r.path == p && r.m == m) return &r; return nullptr; }
};
