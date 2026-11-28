// Icons.cpp - eingebaute + eigene Icons
#include "Icons.h"
#include <Preferences.h>
#include <vector>

namespace icons {

struct Custom {
  String name;
  uint8_t r[8];
};
static std::vector<Custom> custom;

static void fromArt(const IconDef& ic, uint8_t out[8]) {
  for (int y = 0; y < 8; y++) {
    out[y] = 0;
    const char* row = ic.rows[y];
    for (int x = 0; x < 8 && row[x]; x++)
      if (row[x] == '#') out[y] |= 0x80 >> x;
  }
}

static const IconDef* builtin(const char* name) {
  for (int i = 0; i < ICON_COUNT; i++)
    if (strcmp(ICONS[i].name, name) == 0) return &ICONS[i];
  return nullptr;
}

static void persist() {
  JsonDocument d;
  for (auto& c : custom) {
    char hex[17];
    for (int i = 0; i < 8; i++) snprintf(hex + i * 2, 3, "%02x", c.r[i]);
    d[c.name] = hex;
  }
  String s;
  serializeJson(d, s);
  Preferences p;
  p.begin("icons", false);
  p.putString("custom", s);
  p.end();
}

void load() {
  custom.clear();
  Preferences p;
  if (!p.begin("icons", true)) return;
  String s = p.getString("custom", "");
  p.end();
  JsonDocument d;
  if (!s.length() || deserializeJson(d, s) != DeserializationError::Ok) return;
  for (JsonPairConst kv : d.as<JsonObjectConst>()) {
    const char* hex = kv.value().as<const char*>();
    if (!hex || strlen(hex) != 16) continue;
    Custom c;
    c.name = kv.key().c_str();
    for (int i = 0; i < 8; i++) {
      char b[3] = {hex[i * 2], hex[i * 2 + 1], 0};
      c.r[i] = (uint8_t)strtol(b, nullptr, 16);
    }
    custom.push_back(c);
  }
}

bool get(const char* name, uint8_t out[8]) {
  for (auto& c : custom)
    if (c.name == name) { memcpy(out, c.r, 8); return true; }
  const IconDef* ic = builtin(name);
  if (!ic) return false;
  fromArt(*ic, out);
  return true;
}

int width(const uint8_t r[8]) {
  uint8_t all = 0;
  for (int y = 0; y < 8; y++) all |= r[y];
  int w = 0;
  for (int x = 0; x < 8; x++)
    if (all & (0x80 >> x)) w = x + 1;
  return w ? w : 1;
}

String save(const String& name, const uint8_t r[8]) {
  if (name.length() < 1 || name.length() > 16) return "Name: 1-16 Zeichen";
  for (unsigned i = 0; i < name.length(); i++) {
    char c = name[i];
    if (!(isalnum((unsigned char)c) || c == '_' || c == '-')) return "Name: nur a-z, 0-9, _ und -";
  }
  for (auto& c : custom)
    if (c.name == name) { memcpy(c.r, r, 8); persist(); return ""; }
  if ((int)custom.size() >= MAX_CUSTOM) return "hoechstens " + String(MAX_CUSTOM) + " eigene Icons";
  Custom c;
  c.name = name;
  memcpy(c.r, r, 8);
  custom.push_back(c);
  persist();
  return "";
}

bool remove(const String& name) {
  for (size_t i = 0; i < custom.size(); i++)
    if (custom[i].name == name) {
      custom.erase(custom.begin() + i);
      persist();
      return true;
    }
  return false;
}

static void addRows(JsonObject o, const char* name, const uint8_t r[8]) {
  JsonArray a = o[name].to<JsonArray>();
  for (int y = 0; y < 8; y++) {
    char row[9];
    for (int x = 0; x < 8; x++) row[x] = (r[y] & (0x80 >> x)) ? '#' : '.';
    row[8] = 0;
    a.add(row);
  }
}

void listJson(JsonObject o) {
  uint8_t r[8];
  for (int i = 0; i < ICON_COUNT; i++) {
    get(ICONS[i].name, r);                  // eigene Version, falls vorhanden
    addRows(o, ICONS[i].name, r);
  }
  for (auto& c : custom)
    if (!builtin(c.name.c_str())) addRows(o, c.name.c_str(), c.r);
}

void infoJson(JsonObject o) {
  JsonArray cu = o["custom"].to<JsonArray>();
  for (auto& c : custom) cu.add(c.name);
  JsonArray bi = o["builtin"].to<JsonArray>();
  for (int i = 0; i < ICON_COUNT; i++) bi.add(ICONS[i].name);
  o["max"] = MAX_CUSTOM;
}

bool parseRows(JsonArrayConst rows, uint8_t out[8]) {
  if (rows.size() != 8) return false;
  int y = 0;
  for (JsonVariantConst v : rows) {
    const char* s = v.as<const char*>();
    if (!s) return false;
    out[y] = 0;
    for (int x = 0; x < 8 && s[x]; x++)
      if (s[x] == '#') out[y] |= 0x80 >> x;
    y++;
  }
  return true;
}

}  // namespace icons
