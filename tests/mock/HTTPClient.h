#pragma once
#include "WiFi.h"
#include <map>
// Fake: URL -> (Status, Location, Body)
struct FakeResp { int code; std::string location; std::string body; };
extern std::map<std::string, FakeResp> g_http;
extern std::map<std::string, std::string> g_httpHdr;
extern std::map<std::string, int> g_httpGets;           // Abrufe je URL (Tests)   // zuletzt gesetzte Kopfzeilen (addHeader)
struct BodyStream : public Stream {
  std::string d; size_t pos = 0;
  void set(const std::string& s) { d = s; pos = 0; }
  size_t write(uint8_t) override { return 0; }
  int available() override { return d.size() - pos; }
  int read() override { if (pos >= d.size()) return -1; return (uint8_t)d[pos++]; }
  int peek() override { return pos >= d.size() ? -1 : (uint8_t)d[pos]; }
};
enum followRedirects_t { HTTPC_DISABLE_FOLLOW_REDIRECTS, HTTPC_STRICT_FOLLOW_REDIRECTS, HTTPC_FORCE_FOLLOW_REDIRECTS };
class HTTPClient {
  BodyStream body;
  WiFiClient* c = nullptr; std::string url; FakeResp r;
public:
  void setTimeout(uint16_t) {} void setConnectTimeout(int32_t) {} void useHTTP10(bool) {}
  void setUserAgent(const String&) {} void setFollowRedirects(followRedirects_t) {} void setRedirectLimit(uint16_t) {} void collectHeaders(const char**, size_t) {}
  void addHeader(const String& k, const String& v) { g_httpHdr[k.c_str()] = v.c_str(); }
  bool begin(WiFiClient& cl, const String& u) { c = &cl; url = u.c_str(); return url.find("://") != std::string::npos; }
  int GET() { g_httpGets[url]++; auto it = g_http.find(url); if (it == g_http.end()) return -1; r = it->second; body.set(r.body); return r.code; }
  String header(const char*) { return String(r.location.c_str()); }
  Stream* getStreamPtr() { return &body; }
  int getSize() { return r.body.size(); }
  bool connected() { return true; }
  void end() {}
  static String errorToString(int e) { return String("connection refused"); }
};
