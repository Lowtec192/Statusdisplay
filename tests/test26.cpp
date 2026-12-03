// Online-Update von den GitHub-Releases: Pruefen, Hinweis, Installieren mit SHA-256, Fehlerfaelle
#include "../Statusdisplay/Statusdisplay.ino"
#include "../Statusdisplay/Web.cpp"
#include "HTTPClient.h"
#include "Preferences.h"
#include "Update.h"
#include "mbedtls/sha256.h"
#include <iostream>

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { fails++; std::cout << "FEHLER: " << msg << "\n"; } else std::cout << "ok: " << msg << "\n"; } while (0)

static std::string req(const char* path, HTTPMethod method, const std::string& body) {
  server.argv.clear(); server.authOk = true;
  if (body.size()) server.argv["plain"] = body;
  server.find(path, method)->fn();
  return server.body;
}
static void run(int ms) { for (int t = 0; t < ms; t += 5) { loop(); delay(3); } }
static std::string hex(const std::string& d) {
  mbedtls_sha256_context c; mbedtls_sha256_init(&c); mbedtls_sha256_starts(&c, 0);
  mbedtls_sha256_update(&c, (const unsigned char*)d.data(), d.size());
  unsigned char o[32]; mbedtls_sha256_finish(&c, o);
  char h[65]; for (int i = 0; i < 32; i++) snprintf(h + i * 2, 3, "%02x", o[i]); return h;
}
static std::string relJson(const std::string& v, const std::string& bin, const std::string& sha) {
  return "{\"version\":\"" + v + "\",\"files\":{\"c6\":{\"file\":\"statusdisplay-" + v + "-xiao-c6.bin\",\"size\":" +
         std::to_string(bin.size()) + ",\"sha256\":\"" + sha + "\"},\"s3\":{\"file\":\"statusdisplay-" + v +
         "-xiao-s3.bin\",\"size\":1,\"sha256\":\"" + std::string(64, '0') + "\"}}}";
}
static std::string U(const String& s) { return std::string(s.c_str()); }

int main() {
  // Hilfen
  CHECK(hex("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad" &&
        hex("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855", "SHA-256 (Testvektoren)");
  CHECK(FwOnline::cmpVer("3.9", "3.10") < 0 && FwOnline::cmpVer("3.23", "3.23") == 0 && FwOnline::cmpVer("3.23.1", "3.23") > 0 &&
        FwOnline::cmpVer("4.0", "3.99") > 0 && FwOnline::cmpVer("3.2", "3.2.0") == 0, "Versionen vergleichen (3.9 < 3.10)");
  CHECK(U(FwOnline::urlLatest()) == "https://github.com/Lowtec192/Statusdisplay/releases/latest/download/release.json" &&
        U(FwOnline::urlRelease("3.24", "x.bin")) == "https://github.com/Lowtec192/Statusdisplay/releases/download/v3.24/x.bin",
        "Adressen der Releases");
  ReleaseInfo ri;
  CHECK(FwOnline::parse("<html>", "c6", ri).length() && FwOnline::parse("{\"version\":\"3.24\",\"files\":{}}", "c6", ri).length() &&
        FwOnline::parse(String(relJson("3.24", "abc", hex("abc")).c_str()), "c6", ri) == "" && ri.size == 3 && U(ri.file) == "statusdisplay-3.24-xiao-c6.bin",
        "release.json lesen (Datei fuer den eigenen Chip, Fehler bei HTML/ohne Datei)");
  CHECK(FwOnline::parse("{\"version\":\"3.24\",\"files\":{\"c6\":{\"file\":\"../x.bin\",\"size\":3,\"sha256\":\"" + String(hex("abc").c_str()) + "\"}}}", "c6", ri).length(),
        "Dateiname mit / abgelehnt");

  WiFiClient::inbox = std::string("\x20\x02\x00\x00", 4);
  g_nvs["net/ssid"] = "Lowies Bude";
  std::string bin(70000, '\0');
  for (size_t i = 0; i < bin.size(); i++) bin[i] = (char)(i * 7 + 3);
  std::string sha = hex(bin);
  std::string latest = U(FwOnline::urlLatest());
  g_http[latest] = {200, "", relJson("3.99", bin, sha)};
  setup();
  run(300);
  CHECK(fwOnline.daily && !fwOnline.newer(), "Start: taeglich an, noch nichts geprueft");

  // Pruefen
  std::string r = req("/api/online", HTTP_POST, R"({"action":"check"})");
  run(300);
  JsonDocument o; deserializeJson(o, req("/api/online", HTTP_GET, ""));
  std::string os; serializeJson(o, os); std::cout << os << "\n";
  CHECK(o["latest"] == "3.99" && o["newer"] == true && o["current"] == FW_VERSION && o["board"] == "XIAO ESP32-C6", "GitHub geprueft: 3.99 ist neuer");
  JsonDocument st; deserializeJson(st, req("/api/state", HTTP_GET, ""));
  CHECK(st["fw_new"] == "3.99", "Anzeige-Seite bekommt den Hinweis");
  CHECK(req("/api/status", HTTP_GET, "").find("\"fw_latest\":\"3.99\"") != std::string::npos, "/api/status nennt die neue Version");

  // falsche Pruefsumme -> nicht aktiviert
  g_http[U(FwOnline::urlRelease("3.99", "release.json"))] = {200, "", relJson("3.99", bin, std::string(64, 'a'))};
  g_http[U(FwOnline::urlRelease("3.99", "statusdisplay-3.99-xiao-c6.bin"))] = {200, "", bin};
  r = req("/api/online", HTTP_POST, R"({"action":"install"})");
  std::cout << r << "\n";
  run(200);
  CHECK(!ESP.restarted && Update.aborted && !Update.ended && Update.written == bin.size(), "falsche Pruefsumme: geladen, aber verworfen, kein Neustart");
  deserializeJson(o, req("/api/online", HTTP_GET, ""));
  CHECK(std::string(o["install_error"] | "").find("Pruefsumme") != std::string::npos, "Fehler steht in /api/online");

  // kein Release fuer die Version
  g_http[U(FwOnline::urlRelease("3.98", "release.json"))] = {404, "", "Not Found"};
  r = req("/api/online", HTTP_POST, R"({"action":"install","version":"3.98"})");
  run(200);
  deserializeJson(o, req("/api/online", HTTP_GET, ""));
  CHECK(!ESP.restarted && std::string(o["install_error"] | "").find("kein Release") != std::string::npos && o["install_version"] == "3.98", "Version ohne Release: Meldung");

  // Groesse passt nicht
  g_http[U(FwOnline::urlRelease("3.99", "statusdisplay-3.99-xiao-c6.bin"))] = {200, "", bin.substr(0, 1000)};
  g_http[U(FwOnline::urlRelease("3.99", "release.json"))] = {200, "", relJson("3.99", bin, sha)};
  req("/api/online", HTTP_POST, R"({"action":"install"})");
  run(200);
  CHECK(!ESP.restarted && fwOnline.lastErr == 2, "abgeschnittene Datei: abgelehnt");

  // alles passt -> installiert, Neustart
  g_http[U(FwOnline::urlRelease("3.99", "statusdisplay-3.99-xiao-c6.bin"))] = {200, "", bin};
  req("/api/online", HTTP_POST, R"({"action":"install"})");
  run(200);
  CHECK(ESP.restarted && Update.ended && !Update.aborted && Update.written == bin.size(), "richtige Datei: installiert und Neustart");
  ESP.restarted = false;

  // Einstellung
  req("/api/online", HTTP_POST, R"({"daily":false})");
  CHECK(!fwOnline.daily && g_nvs["oupd/daily"] == "0", "taeglich pruefen abschaltbar, gespeichert");
  // GitHub ohne Release
  g_http.erase(latest);
  req("/api/online", HTTP_POST, R"({"action":"check"})");
  run(300);
  deserializeJson(o, req("/api/online", HTTP_GET, ""));
  CHECK(o["error"].is<const char*>() && o["latest"] == "3.99", "Pruefen fehlgeschlagen: Fehler sichtbar, letzter Stand bleibt");

  // Slave bekommt "hol dir X" vom Master -> gleicher Weg, Fehler geht an den Master
  verbund.netUpdateFailed(0);
  std::cout << (fails ? "FEHLER " : "ALLES OK ") << fails << "\n";
  return fails ? 1 : 0;
}
