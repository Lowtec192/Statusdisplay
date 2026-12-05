// Minimal-Nachbildung der Arduino/ESP32-API fuer Host-Tests
#pragma once
// wie sdkconfig.h im Boardpaket: Standard C6, mit -DCONFIG_IDF_TARGET_ESP32S3 als S3 bauen
#if !defined(CONFIG_IDF_TARGET_ESP32S3) && !defined(CONFIG_IDF_TARGET_ESP32C6)
#define CONFIG_IDF_TARGET_ESP32C6 1
#endif
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <string>
#include <map>
#include <algorithm>
#include <functional>
#include <chrono>
#include <thread>
typedef bool boolean;
typedef uint8_t byte;
#define HIGH 1
#define LOW 0
#define OUTPUT 1
#define INPUT 0
#define MSBFIRST 1
#define SPI_MODE0 0
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t*)(p))
#define pgm_read_byte_near(p) (*(const uint8_t*)(p))
#define pgm_read_word(p) (*(const uint16_t*)(p))
#define memcpy_P memcpy
#define strlen_P strlen
#define strncpy_P strncpy
#define F(x) (x)
using std::min; using std::max;
typedef int portMUX_TYPE;
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(m) ((void)(m))
#define portEXIT_CRITICAL(m) ((void)(m))
template<class T, class L, class H> T constrain(T v, L lo, H hi) { return v < (T)lo ? (T)lo : (v > (T)hi ? (T)hi : v); }
extern uint32_t g_millis;
inline uint32_t millis() { return g_millis; }
inline void delay(uint32_t ms) { g_millis += ms; }
inline void yield() {}
#define INPUT_PULLUP 0x05
#define INPUT_PULLDOWN 0x09
void pinMode(uint8_t, uint8_t);
extern int g_bootPin;
#include <vector>
struct ToneEv { uint32_t t; uint32_t f; uint32_t duty; };
extern std::vector<ToneEv> g_tones; extern uint32_t g_ledcF;
extern int g_watchPin; extern std::vector<std::pair<uint32_t, uint8_t>> g_pinEv;
bool ledcAttach(uint8_t pin, uint32_t freq, uint8_t res);
bool ledcWrite(uint8_t pin, uint32_t duty);
extern int g_ledcPin; bool ledcDetach(uint8_t pin);
uint32_t ledcChangeFrequency(uint8_t pin, uint32_t freq, uint8_t res);   // Test: BOOT-Taste
extern std::map<int, int> g_pinIn;   // Eingaenge fuer Tests (Taster); sonst HIGH
inline int digitalRead(uint8_t p) { if (p == 9) return g_bootPin; auto it = g_pinIn.find(p); return it == g_pinIn.end() ? 1 : it->second; }
void digitalWrite(uint8_t, uint8_t);
inline long lroundf_(float f){return lroundf(f);}

class String {
public:
  std::string s;
  String() {}
  String(const char* c) : s(c ? c : "") {}
  String(const std::string& x) : s(x) {}
  String(char c) : s(1, c) {}
  String(int v) : s(std::to_string(v)) {}
  String(unsigned v) : s(std::to_string(v)) {}
  String(long v) : s(std::to_string(v)) {}
  String(unsigned long v) : s(std::to_string(v)) {}
  String(double v, int d = 2) { char b[32]; snprintf(b, 32, "%.*f", d, v); s = b; }
  const char* c_str() const { return s.c_str(); }
  unsigned length() const { return s.size(); }
  bool reserve(unsigned n) { s.reserve(n); return true; }
  char operator[](unsigned i) const { return i < s.size() ? s[i] : 0; }
  char& operator[](unsigned i) { return s[i]; }
  String& operator+=(const String& o) { s += o.s; return *this; }
  String& operator+=(const char* o) { s += o; return *this; }
  String& operator+=(char c) { s += c; return *this; }
  bool concat(const char* c, unsigned n) { s.append(c, n); return true; }
  bool concat(const char* c) { s += c; return true; }
  bool concat(char c) { s += c; return true; }
  friend String operator+(const String& a, const String& b) { return String(a.s + b.s); }
  friend String operator+(const String& a, const char* b) { return String(a.s + b); }
  friend String operator+(const char* a, const String& b) { return String(std::string(a) + b.s); }
  bool operator==(const String& o) const { return s == o.s; }
  bool operator==(const char* o) const { return s == o; }
  bool operator!=(const String& o) const { return s != o.s; }
  bool operator!=(const char* o) const { return s != o; }
  bool operator<(const String& o) const { return s < o.s; }
  bool startsWith(const String& p) const { return s.rfind(p.s, 0) == 0; }
  bool endsWith(const String& p) const { return s.size() >= p.s.size() && s.compare(s.size() - p.s.size(), p.s.size(), p.s) == 0; }
  int indexOf(char c, unsigned from = 0) const { auto r = s.find(c, from); return r == std::string::npos ? -1 : (int)r; }
  int indexOf(const String& c, unsigned from = 0) const { auto r = s.find(c.s, from); return r == std::string::npos ? -1 : (int)r; }
  String substring(unsigned a) const { return a >= s.size() ? String() : String(s.substr(a)); }
  String substring(unsigned a, unsigned b) const { if (a > s.size()) return String(); return String(s.substr(a, b - a)); }
  void trim() { size_t a = s.find_first_not_of(" \t\r\n"); if (a == std::string::npos) { s.clear(); return; } size_t b = s.find_last_not_of(" \t\r\n"); s = s.substr(a, b - a + 1); }
  void toLowerCase() { for (auto& c : s) c = tolower((unsigned char)c); }
  void toUpperCase() { for (auto& c : s) c = toupper((unsigned char)c); }
  long toInt() const { return strtol(s.c_str(), nullptr, 10); }
  float toFloat() const { return strtof(s.c_str(), nullptr); }
  void replace(const String& a, const String& b) { if (a.s.empty()) return; size_t p = 0; while ((p = s.find(a.s, p)) != std::string::npos) { s.replace(p, a.s.size(), b.s); p += b.s.size(); } }
  explicit operator bool() const { return true; }
};

class Print {
public:
  virtual ~Print() {}
  virtual size_t write(uint8_t) = 0;
  virtual size_t write(const uint8_t* b, size_t n) { size_t r = 0; while (n--) r += write(*b++); return r; }
  size_t print(const char* s) { return write((const uint8_t*)s, strlen(s)); }
  size_t println(const char* s = "") { size_t r = print(s); return r + print("\n"); }
  size_t printf(const char* f, ...) __attribute__((format(printf, 2, 3)));
};
class Stream : public Print {
public:
  virtual int available() = 0;
  virtual int read() = 0;
  virtual int peek() = 0;
  virtual void flush() {}
  void setTimeout(unsigned long) {}
  size_t readBytes(char* b, size_t n) { size_t i = 0; while (i < n) { int c = read(); if (c < 0) break; b[i++] = c; } return i; }
};
class HardwareSerial : public Stream {
public:
  void begin(unsigned long) {}
  size_t write(uint8_t c) override { fputc(c, stdout); return 1; }
  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }
};
extern HardwareSerial Serial;
#include <ctime>
inline void configTzTime(const char* tz, const char*, const char* = nullptr, const char* = nullptr) { setenv("TZ", tz, 1); tzset(); }
extern uint32_t g_freeHeap;
struct EspClass { uint32_t getSketchSize(); uint32_t getFreeHeap() { return g_freeHeap; } uint32_t getMinFreeHeap() { return 201234; } void restart() { restarted = true; } bool restarted = false; };
extern EspClass ESP;

inline uint32_t micros() { return g_millis * 1000UL + 500; }
inline float temperatureRead() { return 47.3f; }
inline uint32_t getCpuFrequencyMhz() { return 160; }

inline long random(long n) { return rand() % n; }
inline long random(long a, long b) { return a + rand() % (b - a); }
