// Backup.cpp - Einstellungen sichern/wiederherstellen (siehe Backup.h)
#include "Backup.h"
#include "config.h"
#include "Board.h"
#include <nvs.h>
#include <time.h>
#include <string.h>
#include <vector>

static const char* B64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static String b64enc(const uint8_t* p, size_t n) {
  String o;
  o.reserve((n + 2) / 3 * 4);
  for (size_t i = 0; i < n; i += 3) {
    uint32_t v = (uint32_t)p[i] << 16 | (i + 1 < n ? (uint32_t)p[i + 1] << 8 : 0) | (i + 2 < n ? p[i + 2] : 0);
    o += B64[v >> 18 & 63];
    o += B64[v >> 12 & 63];
    o += i + 1 < n ? B64[v >> 6 & 63] : '=';
    o += i + 2 < n ? B64[v & 63] : '=';
  }
  return o;
}

static bool b64dec(const char* s, std::vector<uint8_t>& out) {
  out.clear();
  uint32_t v = 0;
  int bits = 0;
  for (; *s; s++) {
    if (*s == '=' || *s == '\n' || *s == '\r') continue;
    const char* q = strchr(B64, *s);
    if (!q) return false;
    v = v << 6 | (q - B64);
    bits += 6;
    if (bits >= 8) {
      bits -= 8;
      out.push_back((uint8_t)(v >> bits & 0xFF));
    }
  }
  return true;
}

static const char* typeName(nvs_type_t t) {
  switch (t) {
    case NVS_TYPE_U8: return "u8";
    case NVS_TYPE_I8: return "i8";
    case NVS_TYPE_U16: return "u16";
    case NVS_TYPE_I16: return "i16";
    case NVS_TYPE_U32: return "u32";
    case NVS_TYPE_I32: return "i32";
    case NVS_TYPE_U64: return "u64";
    case NVS_TYPE_I64: return "i64";
    case NVS_TYPE_STR: return "str";
    case NVS_TYPE_BLOB: return "blob";
    default: return nullptr;
  }
}

String backupJson() {
  JsonDocument d;
  d["type"] = "statusdisplay-backup";
  d["version"] = 1;
  d["fw"] = FW_VERSION;
  d["board"] = BOARD_NAME;
  time_t t = time(nullptr);
  if (t > 1700000000) {
    char b[24];
    struct tm tm;
    localtime_r(&t, &tm);
    strftime(b, sizeof b, "%Y-%m-%d %H:%M", &tm);
    d["created"] = b;
  }
  JsonArray pins = d["pins"].to<JsonArray>();
  for (size_t i = 0; i < BOARD_PIN_COUNT; i++) {
    JsonObject p = pins.add<JsonObject>();
    p["g"] = BOARD_PINS[i].gpio;
    p["l"] = BOARD_PINS[i].label;
  }
  JsonObject all = d["nvs"].to<JsonObject>();
  for (const char* ns : BACKUP_NS) {
    nvs_iterator_t it = nullptr;
    if (nvs_entry_find("nvs", ns, NVS_TYPE_ANY, &it) != ESP_OK) continue;
    nvs_handle_t h;
    if (nvs_open(ns, NVS_READONLY, &h) != ESP_OK) { nvs_release_iterator(it); continue; }
    JsonObject o = all[ns].to<JsonObject>();
    while (it) {
      nvs_entry_info_t e;
      nvs_entry_info(it, &e);
      const char* tn = typeName(e.type);
      if (tn) {
        JsonArray a = o[e.key].to<JsonArray>();
        a.add(tn);
        switch (e.type) {
          case NVS_TYPE_U8: { uint8_t v = 0; nvs_get_u8(h, e.key, &v); a.add(v); break; }
          case NVS_TYPE_I8: { int8_t v = 0; nvs_get_i8(h, e.key, &v); a.add(v); break; }
          case NVS_TYPE_U16: { uint16_t v = 0; nvs_get_u16(h, e.key, &v); a.add(v); break; }
          case NVS_TYPE_I16: { int16_t v = 0; nvs_get_i16(h, e.key, &v); a.add(v); break; }
          case NVS_TYPE_U32: { uint32_t v = 0; nvs_get_u32(h, e.key, &v); a.add(v); break; }
          case NVS_TYPE_I32: { int32_t v = 0; nvs_get_i32(h, e.key, &v); a.add(v); break; }
          case NVS_TYPE_U64: { uint64_t v = 0; nvs_get_u64(h, e.key, &v); char t[24]; snprintf(t, sizeof t, "%llu", (unsigned long long)v); a.add(t); break; }
          case NVS_TYPE_I64: { int64_t v = 0; nvs_get_i64(h, e.key, &v); char t[24]; snprintf(t, sizeof t, "%lld", (long long)v); a.add(t); break; }
          case NVS_TYPE_STR: {
            size_t n = 0;
            if (nvs_get_str(h, e.key, nullptr, &n) == ESP_OK && n) {
              std::vector<char> b(n);
              if (nvs_get_str(h, e.key, b.data(), &n) == ESP_OK) a.add(String(b.data()));
            }
            break;
          }
          case NVS_TYPE_BLOB: {
            size_t n = 0;
            if (nvs_get_blob(h, e.key, nullptr, &n) == ESP_OK) {
              std::vector<uint8_t> b(n ? n : 1);
              if (nvs_get_blob(h, e.key, b.data(), &n) == ESP_OK) a.add(b64enc(b.data(), n));
            }
            break;
          }
          default: break;
        }
      }
      if (nvs_entry_next(&it) != ESP_OK) it = nullptr;
    }
    nvs_close(h);
  }
  String s;
  serializeJson(d, s);
  return s;
}

static bool knownNs(const char* ns) {
  for (const char* n : BACKUP_NS) if (!strcmp(n, ns)) return true;
  return false;
}

String backupRestore(JsonVariantConst d, bool withNet, bool withLink, String& report) {
  report = "";
  if (String(d["type"] | "") != "statusdisplay-backup") return "keine Statusdisplay-Sicherung";
  if ((d["version"] | 0) != 1) return "Sicherung hat ein unbekanntes Format";
  JsonObjectConst all = d["nvs"];
  if (all.isNull()) return "Sicherung enthaelt keine Einstellungen";
  // erst alles pruefen, dann schreiben (nichts halb uebernehmen)
  for (JsonPairConst ns : all) {
    if (!knownNs(ns.key().c_str())) return String("unbekannter Bereich: ") + ns.key().c_str();
    for (JsonPairConst kv : ns.value().as<JsonObjectConst>()) {
      JsonArrayConst a = kv.value();
      if (a.size() != 2 || !a[0].is<const char*>() || strlen(kv.key().c_str()) > 15)
        return String("Eintrag ") + ns.key().c_str() + "/" + kv.key().c_str() + " unlesbar";
    }
  }
  // anderes Board? Pins ueber die Beschriftung umrechnen
  String srcBoard = d["board"] | "";
  bool otherBoard = srcBoard.length() && srcBoard != BOARD_NAME;
  auto mapPin = [&](int g, bool& ok) -> int {
    ok = true;
    if (g == 255) return 255;
    const char* label = nullptr;
    for (JsonObjectConst p : d["pins"].as<JsonArrayConst>())
      if ((p["g"] | -1) == g) label = p["l"];
    if (label)
      for (size_t i = 0; i < BOARD_PIN_COUNT; i++)
        if (!strcmp(BOARD_PINS[i].label, label)) return BOARD_PINS[i].gpio;
    ok = false;
    return -1;
  };
  int written = 0;
  for (JsonPairConst ns : all) {
    const char* name = ns.key().c_str();
    if (!withNet && !strcmp(name, "net")) { report += "WLAN nicht uebernommen. "; continue; }
    if (!withLink && !strcmp(name, "link")) { report += "Verbund nicht uebernommen. "; continue; }
    nvs_handle_t h;
    if (nvs_open(name, NVS_READWRITE, &h) != ESP_OK) return String("Speicher ") + name + " nicht beschreibbar";
    nvs_erase_all(h);
    for (JsonPairConst kv : ns.value().as<JsonObjectConst>()) {
      const char* k = kv.key().c_str();
      String t = kv.value()[0].as<String>();
      JsonVariantConst v = kv.value()[1];
      esp_err_t e = ESP_OK;
      if (t == "u8") {
        int x = v.as<int>();
        bool isPin = false;
        if (otherBoard) {
          String nk = String(name) + "/" + k;
          for (const char* p : BACKUP_PINS) if (nk == p) isPin = true;
        }
        if (isPin) {
          bool ok;
          int m = mapPin(x, ok);
          if (!ok) { report += String("Pin ") + k + " (GPIO " + x + ") gibt es hier nicht - Standard. "; continue; }
          if (m != x) report += String("Pin ") + k + ": GPIO " + x + " -> " + m + ". ";
          x = m;
        }
        e = nvs_set_u8(h, k, (uint8_t)x);
      }
      else if (t == "i8") e = nvs_set_i8(h, k, (int8_t)v.as<int>());
      else if (t == "u16") e = nvs_set_u16(h, k, (uint16_t)v.as<unsigned>());
      else if (t == "i16") e = nvs_set_i16(h, k, (int16_t)v.as<int>());
      else if (t == "u32") e = nvs_set_u32(h, k, v.as<uint32_t>());
      else if (t == "i32") e = nvs_set_i32(h, k, v.as<int32_t>());
      else if (t == "u64") e = nvs_set_u64(h, k, strtoull(v.as<const char*>() ? v.as<const char*>() : "0", nullptr, 10));
      else if (t == "i64") e = nvs_set_i64(h, k, strtoll(v.as<const char*>() ? v.as<const char*>() : "0", nullptr, 10));
      else if (t == "str") e = nvs_set_str(h, k, v.as<const char*>() ? v.as<const char*>() : "");
      else if (t == "blob") {
        std::vector<uint8_t> b;
        if (!b64dec(v.as<const char*>() ? v.as<const char*>() : "", b)) { report += String(name) + "/" + k + " beschaedigt. "; continue; }
        e = nvs_set_blob(h, k, b.data(), b.size());
      } else {
        report += String(name) + "/" + k + ": Typ " + t + " unbekannt. ";
        continue;
      }
      if (e == ESP_OK) written++;
    }
    nvs_commit(h);
    nvs_close(h);
  }
  if (otherBoard) report = String("Sicherung von ") + srcBoard + ". " + report;
  report += String(written) + " Einstellungen uebernommen.";
  return "";
}
