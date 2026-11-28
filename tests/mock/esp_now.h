// Mock ESP-NOW: gesendete Pakete landen in g_air, Tests liefern sie an andere Link-Objekte aus
#pragma once
#include <cstdint>
#include <cstring>
#include <vector>
#include <set>
#include <string>
#include "esp_wifi.h"
#define ESP_NOW_ETH_ALEN 6
#define ESP_NOW_KEY_LEN 16
typedef struct { signed rssi : 8; } wifi_pkt_rx_ctrl_t;
typedef struct { uint8_t* src_addr; uint8_t* des_addr; wifi_pkt_rx_ctrl_t* rx_ctrl; } esp_now_recv_info_t;
typedef struct { uint8_t peer_addr[6]; uint8_t lmk[16]; uint8_t channel; wifi_interface_t ifidx; bool encrypt; void* priv; } esp_now_peer_info_t;
typedef void (*esp_now_recv_cb_t)(const esp_now_recv_info_t*, const uint8_t*, int);
struct AirPkt { uint8_t from[6]; uint8_t to[6]; std::vector<uint8_t> data; };
extern std::vector<AirPkt> g_air;           // alles Gesendete
extern uint8_t g_nowSelf[6];               // MAC des "aktuellen" Geraets (Absender)
extern std::set<std::string> g_nowPeers;
extern esp_now_recv_cb_t g_nowRecv;
extern int g_nowInit;
extern bool g_nowFail;                     // Senden schlaegt fehl
inline std::string macKey(const uint8_t* m) { return std::string((const char*)m, 6); }
inline esp_err_t esp_now_init() { g_nowInit++; return ESP_OK; }
inline esp_err_t esp_now_register_recv_cb(esp_now_recv_cb_t cb) { g_nowRecv = cb; return ESP_OK; }
inline bool esp_now_is_peer_exist(const uint8_t* m) { return g_nowPeers.count(macKey(m)); }
inline esp_err_t esp_now_add_peer(const esp_now_peer_info_t* p) { if (g_nowPeers.size() >= 20) return ESP_FAIL; g_nowPeers.insert(macKey(p->peer_addr)); return ESP_OK; }
inline esp_err_t esp_now_del_peer(const uint8_t* m) { g_nowPeers.erase(macKey(m)); return ESP_OK; }
inline esp_err_t esp_now_send(const uint8_t* to, const uint8_t* d, size_t len) {
  if (len > 250 || !g_nowPeers.count(macKey(to))) return ESP_FAIL;
  if (g_nowFail) return ESP_FAIL;
  AirPkt p; memcpy(p.from, g_nowSelf, 6); memcpy(p.to, to, 6); p.data.assign(d, d + len);
  g_air.push_back(p);
  return ESP_OK;
}
