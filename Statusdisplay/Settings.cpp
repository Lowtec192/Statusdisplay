// Settings.cpp
#include "Settings.h"
#include "config.h"
#include <Preferences.h>

Settings settings;

void Settings::reset() {
  ssid = WIFI_SSID;
  pass = WIFI_PASS;
  host = HOSTNAME;
  extAnt = EXT_ANTENNA;
  mqttHost = MQTT_HOST;
  mqttPort = MQTT_PORT;
  mqttUser = MQTT_USER;
  mqttPass = MQTT_PASS;
  mqttBase = MQTT_BASE;
}

void Settings::load() {
  reset();
  Preferences p;
  if (!p.begin("net", true)) return;            // noch nie gespeichert -> Werkseinstellung
  ssid = p.getString("ssid", ssid);
  pass = p.getString("pass", pass);
  host = p.getString("host", host);
  extAnt = p.getBool("extAnt", extAnt);
  mqttHost = p.getString("mqHost", mqttHost);
  mqttPort = p.getUShort("mqPort", mqttPort);
  mqttUser = p.getString("mqUser", mqttUser);
  mqttPass = p.getString("mqPass", mqttPass);
  mqttBase = p.getString("mqBase", mqttBase);
  p.end();
  p.begin("api", true);
  apiKey = p.getString("key", "");
  p.end();
  if (p.begin("sys", true)) {
    dailyOn = p.getBool("don", dailyOn);
    dailyMin = constrain((int)p.getShort("dmin", dailyMin), 0, 1439);
    dailyDark = p.getBool("ddark", dailyDark);
    p.end();
  }
  if (p.begin("ui", true)) {
    uiBg = p.getBool("bg", uiBg);
    uiBlur = constrain((int)p.getUChar("blur", uiBlur), 0, 10);
    uiGray = p.getBool("gray", uiGray);
    uiChange = p.getUShort("chg", uiChange);
    uiTrans = constrain((int)p.getUChar("tr", uiTrans), 0, 100);
    uiPin = p.getString("pin", "");
    p.end();
  }
  resetAuth();
  if (p.begin("auth", true)) {
    webAuth = p.getBool("on", webAuth);
    webUser = p.getString("user", webUser);
    webPass = p.getString("pass", webPass);
    otaPass = p.getString("ota", otaPass);
    otaOn = p.getBool("ota_on", true);
    p.end();
  }
}

void Settings::uiJson(JsonObject o) const {
  o["bg"] = uiBg;
  o["blur"] = uiBlur;
  o["gray"] = uiGray;
  o["change"] = uiChange;
  o["trans"] = uiTrans;
  o["pin"] = uiPin;
}

String Settings::uiFromJson(JsonVariantConst d) {
  if (!d["blur"].isNull() && (d["blur"].as<int>() < 0 || d["blur"].as<int>() > 10)) return "Unschaerfe: 0..10";
  if (!d["change"].isNull() && (d["change"].as<int>() < 0 || d["change"].as<int>() > 10080)) return "Wechsel: 0..10080 min";
  if (!d["trans"].isNull() && (d["trans"].as<int>() < 0 || d["trans"].as<int>() > 100)) return "Transparenz: 0..100";
  if (!d["pin"].isNull()) {
    String pin = d["pin"].as<String>();
    if (pin.length() > 32) return "Bild-Kennung: hoechstens 32 Zeichen";
    for (unsigned i = 0; i < pin.length(); i++)
      if (!isalnum((unsigned char)pin[i])) return "Bild-Kennung: nur a-z und 0-9";
  }
  if (!d["bg"].isNull()) uiBg = d["bg"].as<bool>();
  if (!d["blur"].isNull()) uiBlur = d["blur"].as<int>();
  if (!d["gray"].isNull()) uiGray = d["gray"].as<bool>();
  if (!d["change"].isNull()) uiChange = d["change"].as<int>();
  if (!d["trans"].isNull()) uiTrans = d["trans"].as<int>();
  if (!d["pin"].isNull()) uiPin = d["pin"].as<String>();
  Preferences p;
  p.begin("ui", false);
  p.putBool("bg", uiBg);
  p.putUChar("blur", uiBlur);
  p.putBool("gray", uiGray);
  p.putUShort("chg", uiChange);
  p.putUChar("tr", uiTrans);
  p.putString("pin", uiPin);
  p.end();
  return "";
}

void Settings::saveSys() {
  Preferences p;
  p.begin("sys", false);
  p.putBool("don", dailyOn);
  p.putShort("dmin", dailyMin);
  p.putBool("ddark", dailyDark);
  p.end();
}

void Settings::sysJson(JsonObject o) const {
  o["daily_on"] = dailyOn;
  char t[12];                                     // "HH:MM" (Platz fuer jeden int, sonst warnt der Compiler)
  snprintf(t, sizeof t, "%02d:%02d", dailyMin / 60, dailyMin % 60);
  o["daily_at"] = t;
  o["daily_dark"] = dailyDark;
  JsonObject g = o["mem_guard"].to<JsonObject>();    // nur zur Anzeige
  g["free"] = MEM_GUARD_FREE;
  g["block"] = MEM_GUARD_BLOCK;
}

String Settings::sysFromJson(JsonVariantConst d) {
  if (!d["daily_at"].isNull()) {
    String t = d["daily_at"].as<String>();
    int h = -1, m = -1;
    if (sscanf(t.c_str(), "%d:%d", &h, &m) != 2 || h < 0 || h > 23 || m < 0 || m > 59) return "Uhrzeit: HH:MM";
    dailyMin = h * 60 + m;
  }
  if (!d["daily_on"].isNull()) dailyOn = d["daily_on"].as<bool>();
  if (!d["daily_dark"].isNull()) dailyDark = d["daily_dark"].as<bool>();
  saveSys();
  return "";
}

void Settings::resetAuth() {
  webUser = WEB_USER;
  webPass = WEB_PASS;
  webAuth = strlen(WEB_PASS) > 0;
  otaPass = OTA_PASS;
}

void Settings::saveAuth() {
  Preferences p;
  p.begin("auth", false);
  p.putBool("on", webAuth);
  p.putString("user", webUser);
  p.putString("pass", webPass);
  p.putString("ota", otaPass);
  p.putBool("ota_on", otaOn);
  p.end();
}

void Settings::authJson(JsonObject o) const {
  o["enabled"] = webAuth && webPass.length() > 0;
  o["user"] = webUser;
  o["pass_set"] = webPass.length() > 0;
  o["ota_set"] = otaPass.length() > 0;
  o["ota_on"] = otaOn;
  o["ap_pass"] = webPass.length() >= 8;
}

String Settings::authFromJson(JsonVariantConst d, bool& otaChanged) {
  bool on = d["enabled"].isNull() ? webAuth : d["enabled"].as<bool>();
  String user = d["user"].isNull() ? webUser : d["user"].as<String>();
  String pass = webPass;
  if (d["pass"].is<const char*>() && strlen(d["pass"])) pass = d["pass"].as<String>();
  String ota = otaPass;
  if (d["ota_pass"].is<const char*>() && strlen(d["ota_pass"])) ota = d["ota_pass"].as<String>();
  if (d["ota_clear"] | false) ota = "";
  user.trim();
  if (on) {
    if (user.length() < 1 || user.length() > 32 || user.indexOf(':') >= 0) return "Benutzer: 1-32 Zeichen, ohne Doppelpunkt";
    if (pass.length() < 4) return "Passwort: mindestens 4 Zeichen";
  }
  if (pass.length() > 63 || ota.length() > 63) return "Passwort: hoechstens 63 Zeichen";
  otaChanged = ota != otaPass;
  if (!d["ota_on"].isNull()) otaOn = d["ota_on"].as<bool>();
  webAuth = on;
  webUser = user;
  webPass = pass;
  otaPass = ota;
  saveAuth();
  return "";
}

void Settings::save() {
  Preferences p;
  p.begin("net", false);
  p.putString("ssid", ssid);
  p.putString("pass", pass);
  p.putString("host", host);
  p.putBool("extAnt", extAnt);
  p.putString("mqHost", mqttHost);
  p.putUShort("mqPort", mqttPort);
  p.putString("mqUser", mqttUser);
  p.putString("mqPass", mqttPass);
  p.putString("mqBase", mqttBase);
  p.end();
}

static void saveKey(const String& k) {
  Preferences p;
  p.begin("api", false);
  p.putString("key", k);
  p.end();
}

void Settings::newApiKey() {
  static const char HEXC[] = "0123456789abcdef";
  apiKey = "";
  for (int i = 0; i < 24; i++) apiKey += HEXC[random(16)];   // ESP32: random() nutzt den Hardware-RNG
  saveKey(apiKey);
}

void Settings::clearApiKey() {
  apiKey = "";
  saveKey(apiKey);
}

void Settings::toJson(JsonObject o) const {
  o["ssid"] = ssid;
  o["pass_set"] = pass.length() > 0;
  o["host"] = host;
  o["ext_ant"] = extAnt;
  o["ant_select"] = (bool)BOARD_ANT_SELECT;          // nur wenn das Board intern/extern umschalten kann
  o["mqtt_host"] = mqttHost;
  o["mqtt_port"] = mqttPort;
  o["mqtt_user"] = mqttUser;
  o["mqtt_pass_set"] = mqttPass.length() > 0;
  o["mqtt_base"] = mqttBase;
  o["api_key"] = apiKey;
}

static bool okChars(const String& s, const char* extra) {
  for (unsigned i = 0; i < s.length(); i++) {
    char c = s[i];
    if (!isalnum((unsigned char)c) && !strchr(extra, c)) return false;
  }
  return true;
}

String Settings::fromJson(JsonVariantConst d) {
  Settings n = *this;
  if (d["ssid"].is<const char*>()) n.ssid = (const char*)d["ssid"];
  if (d["pass"].is<const char*>() && strlen(d["pass"])) n.pass = (const char*)d["pass"];
  if (d["pass_clear"] | false) n.pass = "";                     // offenes WLAN
  if (d["host"].is<const char*>()) n.host = (const char*)d["host"];
  if (d["ext_ant"].is<bool>()) n.extAnt = d["ext_ant"];
  if (d["mqtt_host"].is<const char*>()) n.mqttHost = (const char*)d["mqtt_host"];
  if (d["mqtt_port"].is<int>()) n.mqttPort = d["mqtt_port"];
  if (d["mqtt_user"].is<const char*>()) n.mqttUser = (const char*)d["mqtt_user"];
  if (d["mqtt_pass"].is<const char*>() && strlen(d["mqtt_pass"])) n.mqttPass = (const char*)d["mqtt_pass"];
  if (d["mqtt_pass_clear"] | false) n.mqttPass = "";
  if (d["mqtt_base"].is<const char*>()) n.mqttBase = (const char*)d["mqtt_base"];
  n.ssid.trim();
  n.host.trim();
  n.host.toLowerCase();
  n.mqttHost.trim();
  n.mqttBase.trim();

  if (n.ssid.length() < 1 || n.ssid.length() > 32) return "WLAN-Name muss 1-32 Zeichen haben";
  if (n.pass.length() && (n.pass.length() < 8 || n.pass.length() > 63)) return "WLAN-Passwort muss 8-63 Zeichen haben";
  if (n.host.length() < 1 || n.host.length() > 32 || !okChars(n.host, "-")) return "Geraetename: nur a-z, 0-9 und -";
  if (n.mqttHost.length() < 1) return "MQTT-Server fehlt";
  if (n.mqttPort == 0) return "MQTT-Port ungueltig";
  if (n.mqttBase.length() < 1 || !okChars(n.mqttBase, "_-/") || n.mqttBase.endsWith("/"))
    return "Topic-Praefix: nur a-z, 0-9, _ - /";
  *this = n;
  return "";
}
