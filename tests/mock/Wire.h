// Mock I2C: Geraete als Registerbaenke
#pragma once
#include <cstdint>
#include <map>
#include <vector>
struct I2CDev { uint8_t regs[256] = {0}; std::vector<std::pair<uint8_t, uint8_t>> writes; };
extern std::map<uint8_t, I2CDev> g_i2c;
class TwoWire {
  uint8_t cur = 0, ptr = 0; std::vector<uint8_t> w, r; size_t rp = 0;
public:
  bool begin(int, int, uint32_t = 0) { return true; }
  void setClock(uint32_t) {}
  void beginTransmission(int a) { cur = a; w.clear(); }
  size_t write(uint8_t b) { w.push_back(b); return 1; }
  uint8_t endTransmission(bool = true) {
    auto it = g_i2c.find(cur); if (it == g_i2c.end()) return 2;
    if (!w.empty()) { ptr = w[0]; for (size_t i = 1; i < w.size(); i++) { it->second.regs[ptr] = w[i]; it->second.writes.push_back({ptr, w[i]}); ptr++; } }
    return 0; }
  size_t requestFrom(uint8_t a, size_t n) {
    auto it = g_i2c.find(a); r.clear(); rp = 0; if (it == g_i2c.end()) return 0;
    for (size_t i = 0; i < n; i++) r.push_back(it->second.regs[(uint8_t)(ptr + i)]); return n; }
  int available() { return r.size() - rp; }
  int read() { return rp < r.size() ? r[rp++] : -1; }
};
extern TwoWire Wire;
