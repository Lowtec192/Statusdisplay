// Einstellungen sichern/wiederherstellen: Datei, Typen, Blobs, WLAN/Verbund optional, Pins von anderem Board
#include "../Statusdisplay/Statusdisplay.ino"
#include "../Statusdisplay/Web.cpp"
#include "Preferences.h"
#include <iostream>

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { fails++; std::cout << "FEHLER: " << msg << "\n"; } else std::cout << "ok: " << msg << "\n"; } while (0)

static std::string req(const char* path, HTTPMethod method, const std::string& body) {
  server.argv.clear(); server.authOk = true; server.hdrs.clear();
  if (body.size()) server.argv["plain"] = body;
  server.find(path, method)->fn();
  return server.body;
}
static void run(int ms) { for (int t = 0; t < ms; t += 5) { loop(); delay(3); } }
static std::string nv(const char* k) { auto it = g_nvs.find(k); return it == g_nvs.end() ? "<fehlt>" : it->second; }

int main() {
  WiFiClient::inbox = std::string("\x20\x02\x00\x00", 4);
  g_nvs["net/ssid"] = "Lowies Bude";
  g_nvs["net/pass"] = "geheim";
  g_nvsType["net/ssid"] = g_nvsType["net/pass"] = 0x21;
  setup();
  run(200);

  // ein paar Einstellungen mit verschiedenen Typen
  hw.modules = 12; hw.sck = 19; hw.buzzer = 17; hw.trim = -3; hw.save();
  { Preferences p; p.begin("svc", false); std::string b("\x00\x01\xfe\xff{}", 6); p.putBytes("cfg", b.data(), b.size()); p.end(); }
  { Preferences p; p.begin("link", false); p.putString("peer", "aa:bb"); p.end(); }
  { Preferences p; p.begin("diag", false); p.putString("last", "Absturz"); p.end(); }
  auto before = g_nvs;

  std::string f = req("/api/backup", HTTP_GET, "");
  CHECK(server.hdrs["Content-Disposition"].find("attachment; filename=\"statusdisplay-") == 0, "Download mit Dateiname");
  JsonDocument b;
  CHECK(deserializeJson(b, f) == DeserializationError::Ok && b["type"] == "statusdisplay-backup" && b["version"] == 1 &&
        b["fw"] == FW_VERSION && b["board"] == "XIAO ESP32-C6" && b["pins"].size() == BOARD_PIN_COUNT, "Kopf: Typ, Version, Firmware, Board, Pin-Tabelle");
  CHECK(b["nvs"]["hw"]["mods"][0] == "u8" && b["nvs"]["hw"]["mods"][1] == 12 && b["nvs"]["hw"]["btrim"][0] == "i8" &&
        b["nvs"]["hw"]["btrim"][1] == -3 && b["nvs"]["hw"]["rot"][0] == "u16", "Zahlen mit Typ (u8, i8, u16)");
  CHECK(b["nvs"]["svc"]["cfg"][0] == "blob" && b["nvs"]["svc"]["cfg"][1] == "AAH+/3t9", "Blob als Base64");
  CHECK(b["nvs"]["net"]["ssid"][1] == "Lowies Bude" && b["nvs"]["link"]["peer"][1] == "aa:bb", "WLAN und Verbund stehen drin");
  CHECK(b["nvs"]["diag"].isNull(), "Fehlerprotokoll (diag) nicht gesichert");

  // neues Geraet: alles weg (nur das eigene WLAN)
  g_nvs.clear(); g_nvsType.clear();
  g_nvs["net/ssid"] = "Neues WLAN"; g_nvsType["net/ssid"] = 0x21;
  std::string r = req("/api/restore", HTTP_POST, "{\"backup\":" + f + "}");
  std::cout << r << "\n";
  CHECK(r.find("\"ok\":true") != std::string::npos && nv("hw/mods") == "12" && nv("hw/btrim") == "-3" &&
        nv("svc/cfg") == std::string("\x00\x01\xfe\xff{}", 6) && g_nvsType["svc/cfg"] == 0x42 && g_nvsType["hw/btrim"] == 0x11,
        "wiederhergestellt: Werte und Typen gleich");
  CHECK(nv("net/ssid") == "Neues WLAN" && nv("net/pass") == "<fehlt>" && nv("link/peer") == "<fehlt>",
        "ohne Haken: WLAN und Verbund bleiben wie sie sind");
  CHECK(r.find("WLAN nicht uebernommen") != std::string::npos, "Meldung nennt, was nicht uebernommen wurde");
  CHECK(!ESP.restarted, "Antwort kommt vor dem Neustart");
  run(1200);
  CHECK(ESP.restarted, "danach Neustart");
  ESP.restarted = false;

  // mit WLAN und Verbund -> identisch zum Ausgangszustand (ohne diag)
  g_nvs.clear(); g_nvsType.clear();
  r = req("/api/restore", HTTP_POST, "{\"backup\":" + f + ",\"net\":true,\"link\":true}");
  before.erase("diag/last");
  CHECK(r.find("\"ok\":true") != std::string::npos && g_nvs == before, "mit WLAN + Verbund: alles exakt wie vorher");
  run(1200);
  ESP.restarted = false;

  // Datei direkt (ohne Huelle) geht auch
  r = req("/api/restore", HTTP_POST, f);
  CHECK(r.find("\"ok\":true") != std::string::npos, "Sicherung direkt als Body");
  run(1200);
  ESP.restarted = false;

  // kaputte / fremde Dateien: nichts wird angefasst
  auto keep = g_nvs;
  r = req("/api/restore", HTTP_POST, R"({"type":"etwas","version":1,"nvs":{}})");
  CHECK(r.find("keine Statusdisplay-Sicherung") != std::string::npos, "fremde Datei abgelehnt");
  r = req("/api/restore", HTTP_POST, R"({"type":"statusdisplay-backup","version":2,"nvs":{}})");
  CHECK(r.find("unbekanntes Format") != std::string::npos, "neueres Format abgelehnt");
  r = req("/api/restore", HTTP_POST, R"({"type":"statusdisplay-backup","version":1,"nvs":{"hw":{"mods":["u8",3]},"nvs.net":{"x":["u8",1]}}})");
  CHECK(r.find("unbekannter Bereich") != std::string::npos && g_nvs == keep, "unbekannter Bereich: abgelehnt, auch hw unveraendert");
  r = req("/api/restore", HTTP_POST, R"({"type":"statusdisplay-backup","version":1,"nvs":{"hw":{"mods":12}}})");
  CHECK(r.find("unlesbar") != std::string::npos && g_nvs == keep, "Eintrag ohne Typ abgelehnt");
  run(1200);
  CHECK(!ESP.restarted, "bei Fehlern kein Neustart");

  // Sicherung von einem XIAO ESP32-S3: Pins ueber die Beschriftung umrechnen
  // S3: D8 = GPIO 7, D10 = GPIO 9, D7 = GPIO 44; C6: D8 = 19, D10 = 18, D7 = 17
  JsonDocument s3;
  s3["type"] = "statusdisplay-backup"; s3["version"] = 1; s3["board"] = "XIAO ESP32-S3"; s3["fw"] = "3.29";
  const int sg[] = {1, 2, 3, 4, 5, 6, 43, 44, 7, 8, 9};
  for (int i = 0; i < 11; i++) { JsonObject p = s3["pins"].add<JsonObject>(); p["g"] = sg[i]; p["l"] = String("D") + i; }
  JsonObject hwo = s3["nvs"]["hw"].to<JsonObject>();
  auto u8 = [&](const char* k, int v) { JsonArray a = hwo[k].to<JsonArray>(); a.add("u8"); a.add(v); };
  u8("sck", 8);      // D9 -> C6 GPIO 20
  u8("mosi", 9);     // D10 -> 18
  u8("cs", 44);      // D7 -> 17
  u8("sda", 48);     // gibt es nicht in der Tabelle -> faellt weg
  u8("buz", 255);    // kein Summer bleibt kein Summer
  u8("mods", 8);
  std::string s3s; serializeJson(s3, s3s);
  r = req("/api/restore", HTTP_POST, s3s);
  std::cout << r << "\n";
  CHECK(r.find("\"ok\":true") != std::string::npos && nv("hw/sck") == "20" && nv("hw/mosi") == "18" && nv("hw/cs") == "17" &&
        nv("hw/buz") == "255" && nv("hw/mods") == "8", "S3 -> C6: Pins ueber D-Beschriftung umgerechnet");
  CHECK(nv("hw/sda") == "<fehlt>" && r.find("Pin sda (GPIO 48)") != std::string::npos && r.find("Sicherung von XIAO ESP32-S3") != std::string::npos,
        "unbekannter Pin faellt auf Standard zurueck und wird gemeldet");
  run(1200);
  hw.load();
  CHECK(hw.sck == 20 && hw.sda == PIN_SDA && hw.buzzer == -1, "Hardware liest die umgerechneten Pins");

  std::cout << (fails ? "FEHLER " : "ALLES OK ") << fails << "\n";
  return fails ? 1 : 0;
}
