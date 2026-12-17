// Web.cpp
#include "Web.h"
#include "config.h"
#include "Display.h"
#include "Net.h"
#include "Rss.h"
#include "Screens.h"
#include "WebAssets.h"         // Bedienoberflaeche aus web/, gzip (tools/build_web.py)
#include "Icons.h"
#include "Settings.h"
#include "Schedule.h"
#include "Link.h"
#include "Hardware.h"
#include "Sensor.h"
#include "Beeper.h"
#include "OpenSenseMap.h"
#include "OnlineUpdate.h"
#include "History.h"
#include "Klipper.h"
#include "Backup.h"
#include "Weather.h"
#include "Waste.h"
#include "Buttons.h"
#include "Matrix.h"
#include "Iob.h"
#include <esp_ota_ops.h>
#include <esp_heap_caps.h>
#include <Preferences.h>
#include <esp_system.h>
#include <lwip/sockets.h>
#if WDT_SEC
#include <esp_task_wdt.h>
#endif
#include <WiFi.h>
#include <WebServer.h>
#include <Update.h>
#include <ArduinoOTA.h>
#include <ESPmDNS.h>
#include "Json.h"
#include <time.h>

static WebServer server(80);
float g_loopLoad = 0;
float g_loadPart[LOAD_PARTS] = {0};
float g_loopMaxMs = 0;
float g_fps = 0;
static const char* LOAD_NAMES[LOAD_PARTS] = {"web", "net", "link", "sensor", "draw", "show", "other"};
uint32_t g_testUntil = 0;
static bool bodyJson(WebServer& srv, JsonDocument& doc);
static String bodyRaw(WebServer& srv);

// Seite/CSS/JS aus WebAssets.h: liegt gzip-gepackt im Flash, der Browser entpackt selbst
static void sendAsset(const WebAsset& a) {
  server.sendHeader("Content-Encoding", "gzip");
  server.send_P(200, a.type, (const char*)a.data, a.len);
}

void WebUi::begin() {
  // ArduinoOTA: erscheint in der Arduino IDE unter Werkzeuge -> Port als Netzwerk-Port
  ArduinoOTA.setHostname(settings.host.c_str());
  if (settings.otaPass.length()) ArduinoOTA.setPassword(settings.otaPass.c_str());
  ArduinoOTA.onStart([this]() {
    otaActive = true;
    lastPct = -1;
    Serial.println("[ota] Start");
    progress("OTA", 0);
  });
  ArduinoOTA.onProgress([this](unsigned int done, unsigned int total) {
    progress("OTA", total ? (int)(done * 100ULL / total) : 0);
  });
  ArduinoOTA.onEnd([this]() {
    Serial.println("[ota] fertig, Neustart");
    progress("Neustart", 100);
  });
  ArduinoOTA.onError([this](ota_error_t e) {
    Serial.printf("[ota] Fehler %d\n", (int)e);
    otaActive = false;
  });
}

void WebUi::applyOta(bool wasOn, const String& oldPass) {
  if (!started) return;                          // startServer() richtet es dann ohnehin passend ein
  bool passNew = settings.otaPass != oldPass;
  if (passNew && settings.otaPass.length()) ArduinoOTA.setPassword(settings.otaPass.c_str());
  if (wasOn && !settings.otaOn) {
    ArduinoOTA.end();
    MDNS.disableArduino();
    Serial.println("[ota] aus");
  } else if (!wasOn && settings.otaOn) {
    ArduinoOTA.begin();
    MDNS.enableArduino(3232, settings.otaPass.length() > 0);
    Serial.println("[ota] an");
  } else if (settings.otaOn && passNew) {
    MDNS.disableArduino();                       // Passwort-Kennzeichen fuer die IDE auffrischen
    MDNS.enableArduino(3232, settings.otaPass.length() > 0);
  }
}

void WebUi::loop() {
  if (!started) {
    if (!net.wifiOk() && !net.apActive()) return;   // auch im Setup-Hotspot erreichbar
    startServer();
  }
  if (restartAt && (int32_t)(millis() - restartAt) >= 0) { restartAt = 0; ESP.restart(); }
  if (settings.otaOn) ArduinoOTA.handle();
  server.handleClient();
  health(millis());
}

// ---------------------------------------------------------------- Selbstueberwachung
// Freie Sockets: socket() liefert die kleinste freie Nummer -> ungefaehr die Zahl belegter Sockets.
static int socketsUsed() {
  int s = socket(AF_INET, SOCK_STREAM, 0);
  if (s < 0) return -1;                                   // keiner mehr frei
  close(s);
#ifdef LWIP_SOCKET_OFFSET
  return s - LWIP_SOCKET_OFFSET;
#else
  return s;
#endif
}

static const char* resetText(int r) {
  switch (r) {
    case ESP_RST_POWERON: return "Einschalten";
    case ESP_RST_SW: return "Neustart (Software)";
    case ESP_RST_PANIC: return "Absturz";
    case ESP_RST_INT_WDT: case ESP_RST_TASK_WDT: case ESP_RST_WDT: return "Watchdog";
    case ESP_RST_BROWNOUT: return "Unterspannung";
    case ESP_RST_DEEPSLEEP: return "Tiefschlaf";
    default: return "anderer";
  }
}

void WebUi::diagJson(JsonObject o) {
  o["heap"] = ESP.getFreeHeap();
  o["heap_min"] = ESP.getMinFreeHeap();
  o["heap_block"] = (uint32_t)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
  o["sockets"] = socketsUsed();
#ifdef CONFIG_LWIP_MAX_SOCKETS
  o["sockets_max"] = CONFIG_LWIP_MAX_SOCKETS;
#endif
  o["requests"] = reqCount;
  o["uptime"] = millis() / 1000;
  o["reset"] = resetText(esp_reset_reason());
  static String why;
  static bool read = false;
  if (!read) {                                            // eigener Grund fuer den letzten Neustart
    read = true;
    Preferences p;
    if (p.begin("diag", true)) { why = p.getString("why", ""); p.end(); }
  }
  if (why.length()) o["reset_why"] = why;
}

static void restartWith(const char* why, bool quiet = false) {
  Serial.printf("[health] Neustart: %s\n", why);
  Preferences p;
  p.begin("diag", false);
  p.putString("why", why);
  p.putBool("quiet", quiet);                              // nach dem Start dunkel bleiben (nachts)
  p.end();
  delay(200);
  ESP.restart();
}

void WebUi::health(uint32_t now) {
  if (now - hcT < 10000) return;
  hcT = now;
  // 1) Sockets aufgebraucht? Dann nimmt der Webserver keine Verbindungen mehr an
  int used = socketsUsed();
  if (used < 0) {
    sockBad++;
    Serial.println("[health] keine Sockets frei");
    if (sockBad == 3 && !serverRestarted) {               // 30 s: Webserver neu starten
      server.stop();
      server.begin();
      serverRestarted = true;
    } else if (sockBad >= 9) {
      restartWith("keine freien Sockets");
    }
  } else {
    sockBad = 0;
  }
  // 2) Speicherwaechter: zu wenig frei oder so zerstueckelt, dass Antworten nicht mehr passen?
  //    Erst wenn es eine Minute lang so bleibt (kurze Spitzen beim TLS-Handshake sind normal).
  uint32_t block = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
  uint32_t freeH = ESP.getFreeHeap();
  if (block < MEM_GUARD_BLOCK || freeH < MEM_GUARD_FREE) {
    if (++memBad >= 6) {
      static char why[64];
      snprintf(why, sizeof why, "Speicherwaechter: frei %u kB, groesster Block %u kB", (unsigned)(freeH / 1024), (unsigned)(block / 1024));
      restartWith(why, !d.isOn());
    }
  } else {
    memBad = 0;
  }
  // 3) Taeglicher Neustart zur eingestellten Zeit (erst nach 10 min Laufzeit -> keine Schleife in derselben Minute)
  struct tm t;
  if (settings.dailyOn && now > 600000UL && localNow(t) && t.tm_hour * 60 + t.tm_min == settings.dailyMin &&
      (!settings.dailyDark || !d.isOn()))
    restartWith("taeglicher Neustart", !d.isOn());
  // 4) Messwerte jede Minute per MQTT (retained) - so sieht man Lecks ueber Tage
  if (now - diagT >= 60000 || !diagT) {
    diagT = now;
    JsonDocument doc;
    diagJson(doc.to<JsonObject>());
    String s;
    serializeJson(doc, s);
    net.publish("diag", s, true);
    // zusaetzlich einzeln, damit ioBroker & Co. sie direkt als Verlauf aufzeichnen koennen
    net.publish("diag/heap", String((uint32_t)doc["heap"]), true);
    net.publish("diag/heap_block", String((uint32_t)doc["heap_block"]), true);
    net.publish("diag/sockets", String((int)doc["sockets"]), true);
    net.publish("diag/requests", String((uint32_t)doc["requests"]), true);
  }
}

void WebUi::startServer() {
  started = true;
  // mDNS (HOSTNAME.local) unabhaengig von OTA, damit es auch bei abgeschaltetem OTA erreichbar bleibt
  ArduinoOTA.setMdnsEnabled(false);
  MDNS.begin(settings.host.c_str());
  MDNS.addService("http", "tcp", 80);
  MDNS.addServiceTxt("http", "tcp", "device", "statusdisplay");   // damit der ioBroker-Adapter es findet
  MDNS.addServiceTxt("http", "tcp", "version", FW_VERSION);
  if (verbund.role != ROLE_SLAVE) {      // ioBroker-Adapter und Datenpunkt-Auswahl (Slaves: alles ueber den Master)
    iob.begin(IOB_WS_PORT);
    MDNS.addServiceTxt("http", "tcp", "ws", String(IOB_WS_PORT).c_str());
  }
  if (settings.otaOn) {
    ArduinoOTA.begin();                  // Netzwerk-Port in der Arduino IDE
    MDNS.enableArduino(3232, settings.otaPass.length() > 0);
  }

  server.on("/", HTTP_GET, [this]() {
    if (!auth()) return;
    // im Setup-Hotspot (noch kein WLAN) direkt zu den Einstellungen
    if ((net.apActive() && !net.wifiOk()) || verbund.role == ROLE_SLAVE) {   // Slave: keine Anzeige-Seite
      server.sendHeader("Location", "/settings");
      server.send(302, "text/plain", "");
      return;
    }
    sendAsset(INDEX_HTML);
  });
  server.on("/settings", HTTP_GET, [this]() {
    if (!auth()) return;
    sendAsset(SETTINGS_HTML);
  });
  server.on("/values", HTTP_GET, [this]() {          // Werte & Status (System, Sensoren, Empfangenes)
    if (!auth()) return;
    sendAsset(VALUES_HTML);
  });
  server.on("/favicon.ico", HTTP_GET, []() { server.send(204, "text/plain", ""); });
  server.on("/app.css", HTTP_GET, []() {
    server.sendHeader("Cache-Control", "max-age=86400");   // Seiten verlinken mit ?v=<Inhalt>
    sendAsset(APP_CSS);
  });
  server.on("/app.js", HTTP_GET, []() {                // gemeinsames Skript aller Seiten (Hintergrundbild)
    server.sendHeader("Cache-Control", "max-age=86400");   // Seiten verlinken mit ?v=<Inhalt>
    sendAsset(APP_JS);
  });
  server.on("/api/ui", HTTP_GET, [this]() {            // Web-Oberflaeche: {"bg":true,"blur":2,"gray":false,"change":60,"trans":30}
    if (!auth()) return;
    JsonDocument doc;
    settings.uiJson(doc.to<JsonObject>());
    String s;
    serializeJson(doc, s);
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", s);
  });
  server.on("/api/ui", HTTP_POST, [this]() {
    if (!auth()) return;
    JsonDocument doc;
    if (!bodyJson(server, doc)) { reply(false, "kein JSON"); return; }
    String err = settings.uiFromJson(doc.as<JsonVariantConst>());
    reply(!err.length(), err);
  });
  server.on("/api/settings", HTTP_GET, [this]() { if (auth()) handleSettingsGet(); });
  server.on("/api/settings", HTTP_POST, [this]() { if (auth()) handleSettingsPost(); });
  server.on("/api/schedule", HTTP_GET, [this]() {
    if (!auth()) return;
    JsonDocument doc;
    schedule.toJson(doc.to<JsonObject>());
    doc["max"] = MAX_RULES;
    doc["active"] = app.scheduleRule();            // gerade greifende Regel (-1 = Grundhelligkeit)
    doc["active_off"] = app.scheduleOff();
    String s;
    serializeJson(doc, s);
    server.send(200, "application/json", s);
  });
  server.on("/api/schedule", HTTP_POST, [this]() {
    if (!auth()) return;
    JsonDocument doc;
    if (!bodyJson(server, doc)) { reply(false, "kein JSON"); return; }
    String err;
    if (doc["reset"] | false) schedule.reset();
    else err = schedule.fromJson(doc.as<JsonVariantConst>());
    if (!err.length()) schedule.save();
    reply(err.length() == 0, err);
  });
  server.on("/api/scan", HTTP_POST, [this]() {
    if (!auth()) return;
    net.startScan();
    reply(true);
  });
  server.on("/api/scan", HTTP_GET, [this]() {
    if (!auth()) return;
    server.send(200, "application/json", net.scanJson());
  });
  server.on("/api/beep", HTTP_GET, [this]() {
    if (!auth()) return;
    if (server.hasArg("ack") || server.hasArg("play")) { handleBeepPost(); return; }   // auch per GET (Skripte)
    JsonDocument doc;
    alerts.json(doc.to<JsonObject>(), millis());
    String s;
    serializeJson(doc, s);
    server.send(200, "application/json", s);
  });
  // {"ack":true} quittieren · {"play":"alarm"} Ton · sonst Einstellungen {"on":true,"svc_err":true,"repeat":15,...}
  server.on("/api/beep", HTTP_POST, [this]() { if (auth()) handleBeepPost(); });
  server.on("/api/sys", HTTP_GET, [this]() {
    if (!auth()) return;
    JsonDocument doc;
    settings.sysJson(doc.to<JsonObject>());
    String s;
    serializeJson(doc, s);
    server.send(200, "application/json", s);
  });
  server.on("/api/sys", HTTP_POST, [this]() {          // {"daily_on":true,"daily_at":"04:00","daily_dark":true}
    if (!auth()) return;
    JsonDocument doc;
    if (!bodyJson(server, doc)) { reply(false, "kein JSON"); return; }
    String err = settings.sysFromJson(doc.as<JsonVariantConst>());
    reply(!err.length(), err);
  });
  server.on("/api/auth", HTTP_GET, [this]() {
    if (!auth()) return;
    JsonDocument doc;
    settings.authJson(doc.to<JsonObject>());
    String s;
    serializeJson(doc, s);
    server.send(200, "application/json", s);
  });
  server.on("/api/auth", HTTP_POST, [this]() {        // {"enabled":true,"user":"admin","pass":"..","ota_pass":"..","ota_clear":false}
    if (!auth()) return;
    JsonDocument doc;
    if (!bodyJson(server, doc)) { reply(false, "kein JSON"); return; }
    bool ota = false;
    bool wasOn = settings.otaOn;
    String oldPass = settings.otaPass;
    String err = settings.authFromJson(doc.as<JsonVariantConst>(), ota);
    if (err.length()) { reply(false, err); return; }
    if (!(doc["restart"] | true)) {                 // Web-UI: wirkt sofort, nur "ohne Passwort" braucht einen Neustart
      applyOta(wasOn, oldPass);
      bool later = ota && !settings.otaPass.length();    // Passwort entfernen geht nur per Neustart
      if (later) needRestart("OTA-Passwort");
      replySaved(later);
      return;
    }
    reply(true, ota ? "gespeichert, Neustart (IDE-Passwort)" : "gespeichert");
    if (ota) restartAt = millis() + 800;
  });
  server.on("/api/hw", HTTP_GET, [this]() {
    if (!auth()) return;
    JsonDocument doc;
    hw.toJson(doc.to<JsonObject>());
    doc["test"] = g_testUntil ? (int)((g_testUntil - millis()) / 1000) : 0;
    doc["bright_now"] = d.curBrightness();         // Stufe aus Zeitplan/Hand (ohne Ausgleich)
    String s;
    serializeJson(doc, s);
    server.send(200, "application/json", s);
  });
  server.on("/api/hw", HTTP_POST, [this]() { if (auth()) handleHw(); });
  server.on("/api/rack", HTTP_GET, [this]() {
    if (!auth()) return;
    JsonDocument doc;
    uint32_t now = millis();
    env.json(doc["local"].to<JsonObject>(), now);
    doc["sda"] = hw.sda;
    doc["scl"] = hw.scl;
    if (verbund.role != ROLE_SLAVE) rack.json(doc.as<JsonObject>(), now);
    String s;
    serializeJson(doc, s);
    server.send(200, "application/json", s);
  });
  server.on("/api/rack", HTTP_POST, [this]() {          // {"alarm_on":true,"drop":40} / {"reset":true}
    if (!auth()) return;
    JsonDocument doc;
    if (!bodyJson(server, doc)) { reply(false, "kein JSON"); return; }
    if (!doc["alarm_on"].isNull()) rack.alarmOn = doc["alarm_on"].as<bool>();
    if (!doc["drop"].isNull()) {
      int dr = doc["drop"].as<int>();
      if (dr < 10 || dr > 90) { reply(false, "Schwelle: 10..90 %"); return; }
      rack.drop = dr;
    }
    rack.save();
    if (doc["reset"] | false) rack.reset();
    reply(true);
  });
  server.on("/fw.bin", HTTP_GET, [this]() { handleFw(); });     // nur mit Einmal-Code (Verbund-Update)
  server.on("/api/reboot", HTTP_POST, [this]() {
    if (!auth()) return;
    reply(true, "Neustart");
    restartAt = millis() + 800;
  });
  server.on("/api/state", HTTP_GET, [this]() { if (auth()) handleState(); });
  server.on("/api/status", HTTP_GET, [this]() { if (auth()) handleStatus(); });
  server.on("/api/link", HTTP_GET, [this]() {
    if (!auth()) return;
    JsonDocument doc;
    verbund.stateJson(doc.to<JsonObject>(), millis());
    doc["max_slaves"] = LINK_MAX_SLAVES;
    String s;
    serializeJson(doc, s);
    server.send(200, "application/json", s);
  });
  server.on("/api/link", HTTP_POST, [this]() { if (auth()) handleLink(); });
  server.on("/api/scenes", HTTP_GET, [this]() {
    if (!auth()) return;
    JsonDocument doc;
    app.scenesJson(doc.to<JsonObject>());
    doc["max_steps"] = MAX_STEPS;
    doc["role"] = verbund.role == ROLE_MASTER ? "master" : verbund.role == ROLE_SLAVE ? "slave" : "solo";
    String s;
    serializeJson(doc, s);
    server.send(200, "application/json", s);
  });
  server.on("/api/scenes", HTTP_POST, [this]() {
    if (!auth()) return;
    String body = bodyRaw(server);
    if (!body.length()) { reply(false, "kein JSON"); return; }
    String err = app.setScenes(body);
    reply(err.length() == 0, err);
  });
  server.on("/api/frame", HTTP_GET, [this]() { if (auth()) handleFrame(); });
  server.on("/api/text", HTTP_POST, [this]() { if (auth()) handleText(); });
  server.on("/api/text", HTTP_GET, [this]() { if (auth()) handleText(); });
  server.on("/api/cmd", HTTP_POST, [this]() { if (auth()) handleCmd(); });
  server.on("/api/cmd", HTTP_GET, [this]() { if (auth()) handleCmd(); });
  server.on("/api", HTTP_GET, [this]() { if (auth()) handleApiIndex(); });
  server.on("/api/svc", HTTP_GET, [this]() {
    if (!auth()) return;
    JsonDocument doc;
    JsonObject a = doc["tmp"].to<JsonObject>();
    app.stateJson(a);
    JsonDocument out;
    out["services"] = a["services"];
    String s;
    serializeJson(out, s);
    server.send(200, "application/json", s);
  });
  // Feinstaubsensor (Sensor.Community-Firmware): "An eigene API senden" -> Pfad /api/airrohr
  server.on("/api/airrohr", HTTP_POST, [this]() {
    if (!auth()) return;
    JsonDocument doc;
    if (!server.hasArg("plain") || deserializeJson(doc, server.arg("plain")) != DeserializationError::Ok) {
      reply(false, "kein JSON");
      return;
    }
    int n = app.sensorInput(doc.as<JsonVariantConst>());
    if (n < 0) { reply(false, "sensordatavalues fehlt"); return; }
    Serial.printf("[sensor] %d Werte von %s\n", n, (const char*)(doc["esp8266id"] | "?"));
    reply(true);
  });
  // Icons: alle lesen / eigenes speichern / loeschen
  server.on("/api/icons", HTTP_GET, [this]() {
    if (!auth()) return;
    JsonDocument doc;
    icons::listJson(doc["icons"].to<JsonObject>());
    icons::infoJson(doc.as<JsonObject>());
    String s;
    serializeJson(doc, s);
    server.send(200, "application/json", s);
  });
  server.on("/api/icons", HTTP_POST, [this]() {
    if (!auth()) return;
    JsonDocument doc;
    if (!bodyJson(server, doc)) { reply(false, "kein JSON"); return; }
    String name = doc["name"] | "";
    if (doc["delete"] | false) {
      bool ok = icons::remove(name);
      reply(ok, ok ? "Icon geloescht" : "kein eigenes Icon mit diesem Namen");
      return;
    }
    uint8_t r[8];
    if (!icons::parseRows(doc["rows"].as<JsonArrayConst>(), r)) { reply(false, "rows: 8 Zeilen mit # und . erwartet"); return; }
    String err = icons::save(name, r);
    reply(err.length() == 0, err);
  });
  // Eingangsliste: alles, was per MQTT/REST an svc/<key> kam
  server.on("/api/inbox", HTTP_GET, [this]() {
    if (!auth()) return;
    JsonDocument doc;
    app.inboxJson(doc.to<JsonObject>());
    String s;
    serializeJson(doc, s);
    server.send(200, "application/json", s);
  });
  server.on("/api/inbox", HTTP_POST, [this]() {
    if (!auth()) return;
    app.inboxClear();
    reply(true, "Liste geleert");
  });
  // Merken: {"list":"inbox"|"sensor","key":"...","pin":true|false}
  server.on("/api/pin", HTTP_POST, [this]() {
    if (!auth()) return;
    JsonDocument doc;
    if (!bodyJson(server, doc)) { reply(false, "kein JSON"); return; }
    bool ok = app.setPin(doc["list"] | "", doc["key"] | "", doc["pin"] | true);
    reply(ok, ok ? "" : "nicht moeglich (Liste/Name ungueltig oder schon 32 gemerkt)");
  });
  server.on("/api/sensor", HTTP_GET, [this]() {
    if (!auth()) return;
    JsonDocument doc;
    app.sensorJson(doc.to<JsonObject>());
    String s;
    serializeJson(doc, s);
    server.send(200, "application/json", s);
  });
  // openSenseMap: Box, Abrufintervall, Messwerte
  server.on("/api/osm", HTTP_GET, [this]() {
    if (!auth()) return;
    JsonDocument doc;
    osm.stateJson(doc.to<JsonObject>());
    String s;
    serializeJson(doc, s);
    server.send(200, "application/json", s);
  });
  server.on("/api/osm", HTTP_POST, [this]() {
    if (!auth()) return;
    JsonDocument doc;
    if (!bodyJson(server, doc)) { reply(false, "kein JSON"); return; }
    String err = osm.configure(doc.as<JsonVariantConst>());
    reply(!err.length(), err);
  });
  // 3D-Drucker (Klipper/Moonraker): {"printers":[{"name","host","key","on"}]} | {"action":"refresh"}
  server.on("/api/klipper", HTTP_GET, [this]() {
    if (!auth()) return;
    JsonDocument doc;
    klip.stateJson(doc.to<JsonObject>(), millis());
    String s;
    serializeJson(doc, s);
    server.send(200, "application/json", s);
  });
  server.on("/api/klipper", HTTP_POST, [this]() {
    if (!auth()) return;
    JsonDocument doc;
    if (!bodyJson(server, doc)) { reply(false, "kein JSON"); return; }
    String err = klip.configure(doc.as<JsonVariantConst>());
    reply(!err.length(), err);
  });
  // Verlauf fuer die Diagramme: ?range=day (24 h, 5 min) oder sonst 2 h zu je 1 min
  server.on("/api/history", HTTP_GET, [this]() {
    if (!auth()) return;
    JsonDocument doc;
    hist.json(doc.to<JsonObject>(), server.arg("range") == "day", millis());
    String s;
    serializeJson(doc, s);
    server.send(200, "application/json", s);
  });
  // Online-Update von den GitHub-Releases
  server.on("/api/online", HTTP_GET, [this]() {
    if (!auth()) return;
    JsonDocument doc;
    fwOnline.stateJson(doc.to<JsonObject>(), millis());
    String s;
    serializeJson(doc, s);
    server.send(200, "application/json", s);
  });
  server.on("/api/online", HTTP_POST, [this]() {
    if (!auth()) return;
    JsonDocument doc;
    if (!bodyJson(server, doc)) { reply(false, "kein JSON"); return; }
    String act = doc["action"] | "";
    if (act == "check") {
      if (!strlen(FW_REPO)) { reply(false, "Online-Update ist aus (FW_REPO in config.h)"); return; }
      if (!timeValid()) { reply(false, "Uhrzeit noch nicht gestellt - gleich nochmal"); return; }
      fwOnline.checkNow();
      reply(true, "wird geprueft");
    } else if (act == "install") {
      String v = doc["version"] | fwOnline.latestVersion();
      if (!v.length()) { reply(false, "erst pruefen - keine Version bekannt"); return; }
      if (!timeValid()) { reply(false, "Uhrzeit noch nicht gestellt - gleich nochmal"); return; }
      fwOnline.request(v);
      reply(true, "Update auf " + v + " startet - das Geraet startet danach neu");
    } else if (act.length()) {
      reply(false, "action: check / install");
    } else {
      String err = fwOnline.configure(doc.as<JsonVariantConst>());
      reply(!err.length(), err);
    }
  });
  // Wetter (Open-Meteo)
  server.on("/api/weather", HTTP_GET, [this]() {
    if (!auth()) return;
    JsonDocument doc;
    wx.stateJson(doc.to<JsonObject>(), millis());
    String s;
    serializeJson(doc, s);
    server.send(200, "application/json", s);
  });
  server.on("/api/weather", HTTP_POST, [this]() {
    if (!auth()) return;
    JsonDocument doc;
    if (!bodyJson(server, doc)) { reply(false, "kein JSON"); return; }
    String err = wx.configure(doc.as<JsonVariantConst>());
    reply(!err.length(), err);
  });
  // Muellabfuhr (ICS-Kalender)
  server.on("/api/waste", HTTP_GET, [this]() {
    if (!auth()) return;
    JsonDocument doc;
    waste.stateJson(doc.to<JsonObject>(), millis());
    String s;
    serializeJson(doc, s);
    server.send(200, "application/json", s);
  });
  server.on("/api/waste", HTTP_POST, [this]() {
    if (!auth()) return;
    JsonDocument doc;
    if (!bodyJson(server, doc)) { reply(false, "kein JSON"); return; }
    String err = waste.configure(doc.as<JsonVariantConst>());
    reply(!err.length(), err);
  });
  // Kurzzeit-Timer: {"min":10,"name":"Pizza"} | {"sec":90} | {"time":"4:30"} | {"add":60} | {"action":"stop"|"ack"}
  server.on("/api/timer", HTTP_GET, [this]() {
    if (!auth()) return;
    if (server.hasArg("start") || server.hasArg("stop")) {       // auch per GET (Skripte): ?start=10m&name=Tee
      JsonDocument q;
      if (server.hasArg("stop")) q["action"] = "stop";
      else { q["time"] = server.arg("start"); q["name"] = server.arg("name"); }
      String js;
      serializeJson(q, js);
      String err = app.timerCommand(js);
      if (err.length()) { reply(false, err); return; }
    }
    JsonDocument doc;
    app.timerJson(doc.to<JsonObject>(), millis());
    String s;
    serializeJson(doc, s);
    server.send(200, "application/json", s);
  });
  server.on("/api/timer", HTTP_POST, [this]() {
    if (!auth()) return;
    String body = server.hasArg("plain") ? server.arg("plain") : String("");
    if (!body.length()) { reply(false, "Dauer fehlt"); return; }
    String err = app.timerCommand(body);
    reply(!err.length(), err);
  });
  // Digitaler Regen (Matrix-Sync)
  server.on("/api/wstoken", HTTP_GET, [this]() {   // Web-UI: Anmeldung am WebSocket (Datenpunkt-Auswahl)
    if (!auth()) return;
    JsonDocument d;
    d["token"] = iob.token();
    d["port"] = iob.port();
    d["running"] = iob.running();
    d["adapter"] = iob.adapterConnected();
    String s;
    serializeJson(d, s);
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", s);
  });
  server.on("/api/matrix", HTTP_GET, [this]() {
    if (!auth()) return;
    JsonDocument doc;
    mx.stateJson(doc.to<JsonObject>(), millis());
    if (verbund.role == ROLE_SLAVE) doc["slave_raining"] = verbund.slaveRaining(millis());
    String s;
    serializeJson(doc, s);
    server.send(200, "application/json", s);
  });
  server.on("/api/matrix", HTTP_POST, [this]() {
    if (!auth()) return;
    JsonDocument doc;
    if (!bodyJson(server, doc)) { reply(false, "kein JSON"); return; }
    if (verbund.role == ROLE_SLAVE && doc["action"].is<const char*>()) { reply(false, "Slave: Regen startet der Master"); return; }
    String err = mx.configure(doc.as<JsonVariantConst>());
    reply(!err.length(), err);
  });
  // Externe Taster
  server.on("/api/buttons", HTTP_GET, [this]() {
    if (!auth()) return;
    JsonDocument doc;
    buttons.stateJson(doc.to<JsonObject>(), millis());
    String s;
    serializeJson(doc, s);
    server.send(200, "application/json", s);
  });
  server.on("/api/buttons", HTTP_POST, [this]() {
    if (!auth()) return;
    JsonDocument doc;
    if (!bodyJson(server, doc)) { reply(false, "kein JSON"); return; }
    if (!doc["press"].isNull()) {                 // Testen ohne Taster: {"press":1,"long":false}
      int n = doc["press"] | 0;
      if (n < 1 || n > MAX_BUTTONS) { reply(false, "press: 1.." + String(MAX_BUTTONS)); return; }
      if (buttons.onPress) buttons.onPress(n - 1, doc["long"] | false);
      reply(true, "");
      return;
    }
    String err = buttons.configure(doc.as<JsonVariantConst>());
    reply(!err.length(), err);
  });
  // Sicherung aller Einstellungen als Datei (enthaelt Passwoerter!)
  server.on("/api/backup", HTTP_GET, [this]() {
    if (!auth()) return;
    String s = backupJson();
    String name = String("statusdisplay-") + settings.host + ".json";
    server.sendHeader("Content-Disposition", ("attachment; filename=\"" + name + "\"").c_str());
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", s);
  });
  // Wiederherstellen: {"backup":{...},"net":false,"link":false} -> danach Neustart
  server.on("/api/restore", HTTP_POST, [this]() {
    if (!auth()) return;
    JsonDocument doc;
    if (!bodyJson(server, doc)) { reply(false, "kein JSON"); return; }
    JsonVariantConst b = doc["backup"].isNull() ? doc.as<JsonVariantConst>() : doc["backup"].as<JsonVariantConst>();
    String report;
    String err = backupRestore(b, doc["net"] | false, doc["link"] | false, report);
    if (err.length()) { reply(false, err); return; }
    reply(true, report + " Neustart ...");
    restartAt = millis() + 1000;
  });
  server.on("/api/apikey", HTTP_POST, [this]() {
    if (!auth()) return;
    JsonDocument doc;
    bodyJson(server, doc);
    String act = doc["action"] | "";
    if (act == "new") settings.newApiKey();
    else if (act == "clear") settings.clearApiKey();
    else { reply(false, "action: new oder clear"); return; }
    JsonDocument r;
    r["ok"] = true;
    r["api_key"] = settings.apiKey;
    String s;
    serializeJson(r, s);
    server.send(200, "application/json", s);
  });
  server.on("/api/rss", HTTP_POST, [this]() { if (auth()) handleRss(); });
  server.on("/api/services", HTTP_GET, [this]() { if (auth()) handleServicesGet(); });
  server.on("/api/services", HTTP_POST, [this]() { if (auth()) handleServicesPost(); });
  server.on("/api/rss_refresh", HTTP_POST, [this]() {
    if (!auth()) return;
    app.onMessage("cmd/rss_refresh", "");
    reply(true);
  });
  server.on("/update", HTTP_POST, [this]() { handleUploadDone(); }, [this]() { handleUploadData(); });
  server.onNotFound([this]() {
    // CORS-Vorabanfrage (Browser-Dashboards auf anderen Servern)
    if (server.method() == HTTP_OPTIONS) {
      server.sendHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
      server.sendHeader("Access-Control-Allow-Headers", "Content-Type, X-API-Key, Authorization");
      server.send(204, "text/plain", "");
      return;
    }
    // /api/svc/<key>
    String uri = server.uri();
    if (uri.startsWith("/api/svc/")) {
      if (auth()) handleSvc(uri.substring(9));
      return;
    }
    // Captive Portal: im Setup-Hotspot jede fremde Adresse auf die Einstellungen umleiten
    if (net.apActive() && !net.wifiOk()) {
      server.sendHeader("Location", "http://192.168.4.1/settings");
      server.send(302, "text/plain", "");
      return;
    }
    server.send(404, "text/plain", "nicht gefunden");
  });
  static const char* hdrs[] = {"X-API-Key"};
  server.collectHeaders(hdrs, 1);
  server.enableCORS(true);               // Access-Control-Allow-Origin: *
  // handleClient() wartet sonst bei jedem Aufruf ohne Anfrage 1 ms (delay) - das war rund die Haelfte der
  // gemessenen "Last Hauptschleife". Die Schleife pausiert ohnehin selbst (delay(2) am Ende von loop()).
  server.enableDelay(false);
  server.begin();
  Serial.printf("[web] http://%s/  bzw. http://%s.local/\n", WiFi.localIP().toString().c_str(), settings.host.c_str());
}

bool WebUi::authOk() {
  reqCount++;
  if (!settings.webAuth || !settings.webPass.length()) return true;   // Anmeldung ausgeschaltet
  if (settings.apiKey.length()) {
    String k = server.header("X-API-Key");
    if (!k.length()) k = server.arg("apikey");
    if (k.length() && k == settings.apiKey) return true;
  }
  return server.authenticate(settings.webUser.c_str(), settings.webPass.c_str());
}

bool WebUi::auth() {
  if (authOk()) return true;
  server.requestAuthentication(BASIC_AUTH, "Statusdisplay");
  return false;
}

void WebUi::needRestart(const char* what) {
  if (pendingRestart.indexOf(what) >= 0) return;
  if (pendingRestart.length()) pendingRestart += ", ";
  pendingRestart += what;
}

void WebUi::replySaved(bool restartNeeded) {
  JsonDocument doc;
  doc["ok"] = true;
  doc["restart"] = restartNeeded;
  doc["pending"] = pendingRestart;
  String s;
  serializeJson(doc, s);
  server.send(200, "application/json", s);
}

void WebUi::reply(bool ok, const String& msg) {
  JsonDocument doc;
  doc["ok"] = ok;
  if (msg.length()) doc["msg"] = msg;
  String s;
  serializeJson(doc, s);
  server.send(ok ? 200 : 400, "application/json", s);
}

// ------------------------------------------------------------- API
void WebUi::handleState() {
  JsonDocument doc;
  doc["version"] = FW_VERSION;
  doc["host"] = settings.host;
  doc["ip"] = WiFi.localIP().toString();
  doc["rssi"] = WiFi.RSSI();
  doc["mqtt"] = net.mqttOk();
  if (fwOnline.newer()) doc["fw_new"] = fwOnline.latestVersion();   // Hinweis im Kopf der Anzeige-Seite
  doc["uptime"] = millis() / 1000;
  doc["heap"] = ESP.getFreeHeap();
  struct tm t;
  if (localNow(t)) {
    char b[24];
    strftime(b, sizeof b, "%d.%m.%Y %H:%M:%S", &t);
    doc["time"] = b;
  }
  app.stateJson(doc["app"].to<JsonObject>());
  rss.stateJson(doc["rss"].to<JsonObject>());
  JsonObject al = doc["alerts"].to<JsonObject>();
  al["pending"] = alerts.pending();
  JsonArray af = al["faults"].to<JsonArray>();
  for (auto& f : alerts.list()) af.add(f.text);
  JsonObject lk = doc["link"].to<JsonObject>();
  lk["role"] = verbund.role == ROLE_MASTER ? "master" : verbund.role == ROLE_SLAVE ? "slave" : "solo";
  lk["serial"] = verbund.serial;
  if (iob.running()) iob.statusJson(doc["iob"].to<JsonObject>(), millis());
  String s;
  serializeJson(doc, s);
  server.send(200, "application/json", s);
}

// Kompakter Gesamtzustand in EINER Anfrage (ioBroker-Adapter fragt alle paar Sekunden):
// System, Anzeige, Dienste, Stoerungen, Rack-Sensoren und Slaves
void WebUi::handleStatus() {
  uint32_t now = millis();
  JsonDocument doc;
  doc["device"] = "statusdisplay";
  doc["version"] = FW_VERSION;
  doc["build"] = fwBuildText();
  if (fwOnline.newer()) doc["fw_latest"] = fwOnline.latestVersion();   // neuere Version auf GitHub
  doc["host"] = settings.host;
  doc["ip"] = WiFi.localIP().toString();
  doc["rssi"] = WiFi.RSSI();
  doc["uptime"] = now / 1000;
  doc["heap"] = ESP.getFreeHeap();
  doc["heap_block"] = (uint32_t)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
  doc["role"] = verbund.role == ROLE_MASTER ? "master" : verbund.role == ROLE_SLAVE ? "slave" : "solo";
  doc["serial"] = verbund.serial;
  doc["board"] = BOARD_NAME;
  doc["load"] = roundf(g_loopLoad * 10) / 10;         // Last der Hauptschleife in %
  doc["fps"] = roundf(g_fps * 10) / 10;
  doc["scroll_ms"] = app.scrollMs;                     // Lauftext-Tempo (ms pro Pixel)
  {
    JsonDocument a;
    app.stateJson(a.to<JsonObject>());
    static const char* KEYS[] = {"mode", "screen", "brightness", "bright_auto", "on", "sched_off", "sched_rule",
                                 "page", "prio", "prio_blink", "ticker", "services_on", "text_on"};
    for (const char* k : KEYS) doc[k] = a[k];
    JsonArray sv = doc["services"].to<JsonArray>();
    for (JsonObject s : a["services"].as<JsonArray>()) {
      JsonObject o = sv.add<JsonObject>();
      o["key"] = s["key"];
      o["label"] = s["label"];
      o["s"] = s["s"];
      o["stale"] = s["stale"] | false;
      if (!s["v"].isNull()) o["v"] = s["v"];
    }
  }
  {
    JsonDocument r;
    rss.stateJson(r.to<JsonObject>());
    doc["rss_on"] = r["enabled"] | false;
  }
  doc["faults_pending"] = alerts.pending();
  JsonArray fl = doc["faults"].to<JsonArray>();
  for (auto& f : alerts.list()) {
    JsonObject o = fl.add<JsonObject>();
    o["key"] = f.key;
    o["text"] = f.text;
    o["alarm"] = f.level == BEEP_ALARM;
  }
  JsonArray se = doc["sensors"].to<JsonArray>();
  if (verbund.role != ROLE_SLAVE) {
    JsonDocument r;
    rack.json(r.to<JsonObject>(), now);
    doc["alarm"] = r["alarm"];
    for (JsonObject d : r["devices"].as<JsonArray>()) {
      JsonObject o = se.add<JsonObject>();
      for (const char* k : {"serial", "name", "chip", "temp", "hum", "press", "gas", "age", "alarm", "warm"})
        if (!d[k].isNull()) o[k] = d[k];
    }
  } else {
    JsonDocument r;
    env.json(r.to<JsonObject>(), now);
    if (strlen(r["chip"] | "")) {
      JsonObject o = se.add<JsonObject>();
      o["serial"] = verbund.serial;
      for (const char* k : {"chip", "temp", "hum", "press", "gas"})
        if (!r[k].isNull()) o[k] = r[k];
    }
  }
  if (app.timerRunning() || app.timerRinging()) app.timerJson(doc["timer"].to<JsonObject>(), now);
  if (buttons.any()) buttons.statusJson(doc["buttons"].to<JsonArray>(), now);
  if (iob.running()) iob.statusJson(doc["iob"].to<JsonObject>(), now);
  if (verbund.role != ROLE_SLAVE) {
    JsonObject m = doc["matrix"].to<JsonObject>();
    m["active"] = mx.run.active && !mx.run.stopping;
    m["visible"] = mx.visible(now);
    if (mx.run.active) m["src"] = mx.runSrc;
  }
  if (verbund.role != ROLE_SLAVE && wx.data().ok) wx.statusJson(doc["weather"].to<JsonObject>());
  if (verbund.role != ROLE_SLAVE && waste.enabled()) waste.statusJson(doc["waste"].to<JsonObject>());
  if (verbund.role != ROLE_SLAVE && klip.printers.size()) {   // Klipper-Drucker (fuer ioBroker & Co.)
    JsonDocument k;
    klip.stateJson(k.to<JsonObject>(), now);
    JsonArray ka = doc["klipper"].to<JsonArray>();
    for (JsonObject x : k["printers"].as<JsonArray>()) {
      JsonObject o = ka.add<JsonObject>();
      for (const char* f : {"name", "reachable", "state", "state_text", "file", "progress", "remain", "nozzle", "nozzle_target", "bed", "bed_target", "layer", "layers", "error"})
        if (!x[f].isNull()) o[f] = x[f];
    }
  }
  JsonArray sl = doc["slaves"].to<JsonArray>();
  if (verbund.role == ROLE_MASTER) {
    JsonDocument l;
    verbund.stateJson(l.to<JsonObject>(), now);
    for (JsonObject x : l["slaves"].as<JsonArray>()) {
      JsonObject o = sl.add<JsonObject>();
      for (const char* k : {"serial", "name", "online", "paired", "modules", "rssi", "fw", "outdated", "led"})
        if (!x[k].isNull()) o[k] = x[k];
      o["prio"] = app.zonePrioText(x["serial"] | "");
    }
  }
  String s;
  serializeJson(doc, s);
  server.send(200, "application/json", s);
}

// Eingabe: JSON im Body oder - fuer einfache Werkzeuge - URL-/Formularparameter (?text=Hallo&prio=1)
static bool bodyJson(WebServer& srv, JsonDocument& doc) {
  if (srv.hasArg("plain") && srv.arg("plain").length())
    return deserializeJson(doc, srv.arg("plain")) == DeserializationError::Ok;
  static const char* BOOLS[] = {"prio", "blink", "clear", "prio_clear", "services_on", "text_on", "rss_on", "enabled", "reset", "force", "mirror", "reverse", "on", "alarm_on", "enabled", "ota_clear", "ack", "svc_err", "stale", "smell", "slave", "mqtt", "prio", "quiet", "slaves", "daily_on", "daily_dark"};
  bool any = false;
  for (int i = 0; i < srv.args(); i++) {
    String k = srv.argName(i), v = srv.arg(i);
    if (k == "plain" || k == "apikey") continue;
    any = true;
    String l = v;
    l.toLowerCase();
    bool isBool = false;
    for (auto b : BOOLS) if (k == b) isBool = true;
    if (l == "true" || l == "on" || (isBool && (l == "1" || l == "ja" || l == ""))) doc[k] = true;
    else if (l == "false" || l == "off" || (isBool && (l == "0" || l == "nein"))) doc[k] = false;
    else {
      char* end = nullptr;
      long n = strtol(v.c_str(), &end, 10);
      if (v.length() && end && *end == 0) doc[k] = n;
      else doc[k] = v;
    }
  }
  return any;
}

// Body als Rohtext (fuer MQTT-gleiche Payloads), sonst JSON aus den Parametern
static String bodyRaw(WebServer& srv) {
  if (srv.hasArg("plain") && srv.arg("plain").length()) return srv.arg("plain");
  JsonDocument d;
  if (!bodyJson(srv, d)) return "";
  String s;
  serializeJson(d, s);
  return s;
}

void WebUi::handleText() {
  JsonDocument doc;
  if (!bodyJson(server, doc) || !doc["text"].is<const char*>() || (!strlen(doc["text"]) && !(doc["prio"] | false))) {
    reply(false, "Feld 'text' fehlt");
    return;
  }
  if (!doc["zone"].isNull()) {                     // eigener Prio-Text fuer ein Display des Verbunds
    if (!(doc["prio"] | false)) {
      reply(false, "'zone' gibt es nur zusammen mit prio:true");
      return;
    }
    int sp = doc["speed"] | 0;
    if (sp && !App::speedOk(sp)) { reply(false, String("speed: ") + SCROLL_MIN + ".." + SCROLL_MAX + " ms pro Pixel"); return; }
    String err = app.setZonePrio(doc["zone"].as<String>(), doc["text"].as<String>(), doc["blink"] | false, sp);
    reply(!err.length(), err);
    return;
  }
  if (!doc["speed"].isNull() && !App::speedOk(doc["speed"].as<int>())) {
    reply(false, String("speed: ") + SCROLL_MIN + ".." + SCROLL_MAX + " ms pro Pixel (kleiner = schneller)");
    return;
  }
  if (!(doc["prio"] | false) && !app.textEnabled()) {
    reply(false, "Lauftexte sind ausgeschaltet (Schalter 'aktiv')");
    return;
  }
  String raw;
  serializeJson(doc, raw);
  app.onMessage("text", raw);
  reply(true);
}

void WebUi::handleCmd() {
  JsonDocument doc;
  if (!bodyJson(server, doc)) {
    reply(false, "kein JSON");
    return;
  }
  if (doc["mode"].is<const char*>()) app.onMessage("cmd/mode", (const char*)doc["mode"]);
  if (doc["brightness"].is<int>()) app.onMessage("cmd/brightness", String((int)doc["brightness"]));
  if (!doc["scroll_ms"].isNull()) {                // Lauftext-Tempo fuer alle (ms pro Pixel)
    String err = app.setScrollMs(doc["scroll_ms"].as<int>());
    if (err.length()) { reply(false, err); return; }
  }
  if (doc["clear"] | false) app.onMessage("cmd/clear", "1");
  if (doc["prio_clear"].is<bool>()) {
    if (doc["prio_clear"].as<bool>()) app.onMessage("cmd/prio_clear", "1");
  } else if (!doc["prio_clear"].isNull()) {       // "alle" oder ein Display (Name/Seriennummer)
    String z = doc["prio_clear"].as<String>();
    String l = z;
    l.toLowerCase();
    if (l != "alle" && l != "all" && l != "*") {
      String err = app.setZonePrio(z, "", false);
      if (err.length()) { reply(false, err); return; }
    } else {
      app.onMessage("cmd/prio_clear", "alle");
    }
  }
  // Schalter "aktiv": {"services_on":true} / {"text_on":false} / {"rss_on":true}
  JsonDocument en;
  if (doc["services_on"].is<bool>()) en["services"] = doc["services_on"];
  if (doc["text_on"].is<bool>()) en["text"] = doc["text_on"];
  if (doc["rss_on"].is<bool>()) en["rss"] = doc["rss_on"];
  if (en.size()) {
    String s;
    serializeJson(en, s);
    app.onMessage("cmd/enable", s);
  }
  reply(true);
}

void WebUi::handleRss() {
  JsonDocument doc;
  if (!bodyJson(server, doc)) {
    reply(false, "kein JSON");
    return;
  }
  String err = rss.configure(bodyRaw(server));
  reply(err.length() == 0, err);
}

// Live-Vorschau: kompakt als Text "<breite>,<helligkeit>,<an>,<hex>,<ledfarbe>" (wird mehrmals pro Sekunde abgefragt)
// ?zone=N: Bild einer Zone im Verbund, ?zone=all: alle Zonen, eine Zeile je Zone
void WebUi::handleFrame() {
  static const char HEX_[] = "0123456789abcdef";
  String zs = server.hasArg("zone") ? server.arg("zone") : String("0");
  int from = 0, to = 0;
  if (zs == "all") to = app.zoneCount() - 1;
  else from = to = zs.toInt();
  String s;
  s.reserve((to - from + 1) * (d.frameBytes() * 2 + 16));
  for (int z = from; z <= to; z++) {
    Display* zd = app.zoneDisplay(z);
    if (!zd) zd = &d;
    int nb = zd->frameBytes();
    const uint8_t* f = zd->frame();
    if (z > from) s += "\n";
    s += String(zd->W) + "," + String(d.curBrightness()) + "," + ((z == 0 ? d.isOn() : app.zoneLit(z)) ? "1" : "0") + ",";
    for (int i = 0; i < nb; i++) {
      s += HEX_[f[i] >> 4];
      s += HEX_[f[i] & 15];
    }
    s += ',';
    char c = z > 0 && z - 1 < (int)verbund.slaves.size() ? verbund.slaves[z - 1].led : hw.led;
    s += c ? c : LED_COLOR;
  }
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "text/plain", s);
}

// Dienst-Wert setzen: wie MQTT svc/<key>
void WebUi::handleSvc(const String& key) {
  if (!key.length() || key.indexOf('/') >= 0) { reply(false, "Name fehlt"); return; }
  String payload;
  if (server.hasArg("plain") && server.arg("plain").length()) {
    payload = server.arg("plain");                       // 42 / ok / {"v":42,...}
  } else {
    JsonDocument d;                                      // ?v=42&s=ok&t=21°
    if (server.hasArg("v")) d["v"] = server.arg("v").toFloat();
    if (server.hasArg("s")) d["s"] = server.arg("s");
    if (server.hasArg("t")) d["t"] = server.arg("t");
    if (!d.size()) { reply(false, "Wert fehlt: Body oder ?v= / ?s= / ?t="); return; }
    serializeJson(d, payload);
  }
  bool mapped = app.svcInput(key, payload, "REST");
  reply(true, mapped ? "" : "empfangen, aber kein Dienst mit diesem Namen (siehe Einstellungen -> Empfangene Werte)");
}

// Selbstbeschreibung der API
void WebUi::handleApiIndex() {
  JsonDocument doc;
  doc["name"] = "Statusdisplay";
  doc["version"] = FW_VERSION;
  doc["auth"] = "Basic-Auth oder Header X-API-Key / ?apikey=";
  JsonArray a = doc["endpoints"].to<JsonArray>();
  const char* E[][2] = {
    {"GET /api/state", "Zustand: Modus, Helligkeit, Dienste, RSS, System"},
    {"GET /api/frame", "aktuelles Displaybild (Breite,Helligkeit,an,Hex,LED-Farbe); ?zone=N bzw. ?zone=all im Verbund"},
    {"GET|POST /api/link", "Verbund: Rolle, Slaves (add/remove/rename/move/identify), Suche"},
    {"GET|POST /api/beep", "Beeper: Stoerungen, {\"ack\":true}, {\"play\":\"alarm\"}, {\"rtttl\":\"Name:d=4,o=5,b=120:c,e,g\"}, {\"melodies\":{\"info\":\"..\"}}, Einstellungen"},
    {"GET|POST /api/auth", "Zugang + OTA: {\"enabled\":true,\"user\":\"admin\",\"pass\":\"..\",\"ota_on\":true,\"ota_pass\":\"..\"}"},
    {"GET /api/status", "kompakter Gesamtzustand: System, Anzeige, Dienste, Stoerungen, Sensoren, Slaves (fuer Integrationen)"},
    {"GET|POST /api/ui", "Web-Oberflaeche: {\"bg\":true,\"blur\":2,\"gray\":false,\"change\":60,\"trans\":30,\"pin\":\"\"} (Hintergrundbild von picsum.photos, pin = festes Bild)"},
    {"GET|POST /api/rack", "Rack-Sensoren (BME280/680): Werte, Geruchsalarm {\"alarm_on\":true,\"drop\":40}"},
    {"GET|POST /api/hw", "Hardware: Module, Ausrichtung, Pins, Testbild {\"action\":\"test\"}"},
    {"GET|POST /api/scenes", "Verbund: Szenen-Tabelle {\"steps\":[{\"until\":\"time\",\"sec\":10,\"c\":{\"M\":\"auto\"}}],\"prio\":[\"*\"],\"text\":[\"M\"]}"},
    {"GET /api/svc", "alle Dienste mit Werten"},
    {"POST|GET /api/svc/<key>", "Wert setzen: Body 42 / ok / {\"v\":42,\"s\":\"warn\",\"t\":\"21°\"} oder ?v=&s=&t="},
    {"POST /api/airrohr", "Messwerte vom Feinstaubsensor (Sensor.Community, 'An eigene API senden')"},
    {"GET /api/sensor", "zuletzt empfangene Sensorwerte"},
    {"GET|POST /api/klipper", "3D-Drucker (Moonraker): {\"printers\":[{\"name\":\"AM8\",\"host\":\"192.168.1.20\",\"key\":\"\",\"on\":true}]} | {\"action\":\"refresh\"}"},
    {"GET /api/history", "Verlauf CPU-Last, Temperatur, WLAN, Speicher: ?range=day (24 h) sonst 2 h"},
    {"GET|POST /api/online", "Online-Update von GitHub: {\"action\":\"check\"} | {\"action\":\"install\",\"version\":\"3.23\"} | {\"daily\":true}"},
    {"GET|POST /api/osm", "openSenseMap: {\"enabled\":true,\"box\":\"<ID oder Link>\",\"interval\":5,\"max_age\":60} | {\"action\":\"refresh\"}"},
    {"GET /api/inbox", "zuletzt per MQTT/REST empfangene svc-Werte (auch ohne Dienst); POST leert die Liste"},
    {"POST|GET /api/text", "{\"text\":\"..\"} | Prio: {\"text\":\"..\",\"prio\":true,\"blink\":true} | ?text=..&prio=1 | optional \"speed\": ms pro Pixel (10..120, sonst Einstellung)"},
    {"POST|GET /api/cmd", "mode, brightness (-1=auto), clear, prio_clear, services_on, text_on, rss_on, scroll_ms (Lauftext-Tempo)"},
    {"GET|POST /api/services", "Dienste-Liste lesen/ersetzen"},
    {"POST /api/rss", "RSS-Feeds einstellen"},
    {"POST /api/rss_refresh", "RSS sofort laden"},
    {"GET|POST /api/schedule", "Helligkeit/Zeitplan"},
    {"GET|POST /api/settings", "WLAN/MQTT (POST startet neu, mit \"restart\":false nicht)"},
    {"GET|POST /api/weather", "Wetter (Open-Meteo): {\"enabled\":true,\"lat\":50.83,\"lon\":12.92,\"place\":\"Chemnitz\",\"interval\":15} | {\"action\":\"refresh\"}"},
    {"GET|POST /api/waste", "Muellabfuhr (ICS): {\"enabled\":true,\"url\":\"https://..\",\"remind\":\"18:00\",\"beep\":true,\"filter\":\"Gelb, Bio\"} | {\"action\":\"refresh\"|\"ack\"}"},
    {"GET|POST /api/timer", "Kurzzeit-Timer: {\"min\":10,\"name\":\"Pizza\"} | {\"sec\":90} | {\"time\":\"4:30\"} | {\"add\":60} | {\"action\":\"stop\"|\"ack\"}; GET ?start=10m"},
    {"GET|POST /api/matrix", "Regen: {\"action\":\"start\",\"dur\":60,\"spd\":100,\"dens\":60,\"grp\":\"*\"} | {\"action\":\"stop\",\"fade\":1000} | Einstellungen enabled/net/broadcast/gap/hello/group"},
    {"GET|POST /api/buttons", "Taster: {\"buttons\":[{\"pin\":0,\"name\":\"Flur\",\"short\":\"ack\",\"long\":\"timer\",\"long_arg\":\"10\"}]} | {\"press\":1,\"long\":false}"},
    {"GET /api/wstoken", "Anmeldung am WebSocket (Port 81) fuer die Datenpunkt-Auswahl; den ioBroker-Adapter beschreibt die README"},
    {"GET /api/backup", "alle Einstellungen als JSON-Datei (enthaelt Passwoerter)"},
    {"POST /api/restore", "Sicherung einspielen: {\"backup\":{...},\"net\":false,\"link\":false} -> Neustart"},
    {"POST /api/reboot", "Neustart"},
    {"POST /update", "Firmware hochladen (multipart)"},
  };
  for (auto& e : E) {
    JsonObject o = a.add<JsonObject>();
    o["path"] = e[0];
    o["info"] = e[1];
  }
  String s;
  serializeJson(doc, s);
  server.send(200, "application/json", s);
}

// Verbund: {"action":"role","role":"master|slave|solo","key":".."} (Neustart bei Rollenwechsel)
//          {"action":"add","serial":"A1B2C3","name":"..","force":false} / remove / rename / move(dir) / identify
//          {"action":"unpair"} (Slave)
void WebUi::handleLink() {
  JsonDocument doc;
  if (!bodyJson(server, doc)) { reply(false, "kein JSON"); return; }
  // Text-Felder: aus URL-Parametern roh uebernehmen (sonst wird "012345" zur Zahl)
  auto str = [&](const char* k) -> String {
    if (server.hasArg(k)) return server.arg(k);
    return doc[k].isNull() ? String("") : doc[k].as<String>();
  };
  String a = str("action");
  String serial = str("serial");
  serial.trim();
  serial.toUpperCase();
  if (a == "role") {
    String r = str("role");
    uint8_t nr = r == "master" ? ROLE_MASTER : r == "slave" ? ROLE_SLAVE : r == "solo" ? ROLE_SOLO : 255;
    if (nr == 255) { reply(false, "Rolle: solo / master / slave"); return; }
    bool restart = nr != verbund.role;
    if (!doc["key"].isNull() || server.hasArg("key")) {
      String k = str("key");
      k.trim();
      if (k.length() > 32) { reply(false, "Netzschluessel: hoechstens 32 Zeichen"); return; }
      verbund.key = k;                         // wirkt sofort (save() rechnet neu)
    }
    uint8_t old = verbund.role;
    verbund.role = nr;
    verbund.save();
    if (restart) verbund.role = old;           // neue Rolle gilt erst nach dem Neustart
    reply(true, restart ? "gespeichert, Neustart" : "gespeichert");
    if (restart) restartAt = millis() + 800;
    return;
  }
  if (a == "unpair") {
    if (verbund.role != ROLE_SLAVE) { reply(false, "nur als Slave"); return; }
    verbund.unpair();
    reply(true);
    return;
  }
  if (verbund.role != ROLE_MASTER) { reply(false, "nur als Master"); return; }
  if (a == "add") {
    String err = verbund.add(serial, str("name"), doc["force"] | false);
    reply(!err.length(), err);
  } else if (a == "remove") {
    bool ok = verbund.remove(serial);
    reply(ok, ok ? "" : "unbekannte Seriennummer");
  } else if (a == "rename") {
    bool ok = verbund.rename(serial, str("name"));
    reply(ok, ok ? "" : "unbekannte Seriennummer");
  } else if (a == "move") {
    bool ok = verbund.move(serial, doc["dir"] | 1);
    reply(ok, ok ? "" : "geht nicht");
  } else if (a == "update") {
    String err = verbund.update(serial);
    reply(!err.length(), err.length() ? err : String("Update gestartet"));
  } else if (a == "update_all") {
    int n = verbund.updateAll();
    reply(true, n ? String(n) + " Slave(s) eingereiht" : String("alle aktuell"));
  } else if (a == "autoupd") {
    verbund.autoUpd = doc["on"] | false;
    verbund.save();
    reply(true);
  } else if (a == "identify") {
    bool ok = verbund.identify(serial, doc["sec"] | 6);
    reply(ok, ok ? "" : "Slave nicht erreichbar (noch nie gesehen?)");
  } else {
    reply(false, "action: add / remove / rename / move / identify / update / update_all / autoupd / role / unpair");
  }
}

// Verbund: laufende Firmware an einen Slave geben. Der Slave holt sie mit dem Einmal-Code aus dem
// ESP-NOW-Paket; gelesen wird direkt aus der eigenen App-Partition (es muss keine .bin abgelegt werden).
void WebUi::handleFw() {
  if (!verbund.fwTokenOk(server.arg("t"))) {
    server.send(403, "text/plain", "Code ungueltig");
    return;
  }
  const esp_partition_t* part = esp_ota_get_running_partition();
  uint32_t size = ESP.getSketchSize();
  if (!part || !size || size > part->size) {
    server.send(500, "text/plain", "Firmware nicht lesbar");
    return;
  }
  server.setContentLength(size);
  server.send(200, "application/octet-stream", "");
  static uint8_t buf[2048];
  for (uint32_t off = 0; off < size;) {
    uint32_t n = size - off < sizeof buf ? size - off : sizeof buf;
    if (esp_partition_read(part, off, buf, n) != ESP_OK) break;
    server.sendContent((const char*)buf, n);
    off += n;
#if WDT_SEC
    esp_task_wdt_reset();
#endif
  }
}

// Beeper: {"ack":true} quittieren · {"play":"alarm"} Ton · sonst Einstellungen {"on":true,"svc_err":true,"repeat":15,...}
void WebUi::handleBeepPost() {
  JsonDocument doc;
  if (!bodyJson(server, doc)) { reply(false, "kein JSON"); return; }
  if (doc["ack"] | false) {
    alerts.ack();
    beeper.stop();
    if (app.onAck) app.onAck();
    reply(true, "quittiert");
    return;
  }
  if (doc["rtttl"].is<const char*>()) {           // Melodie direkt abspielen (auch an den Slaves)
    String m = doc["rtttl"].as<String>();
    m.trim();
    String e = Beeper::rtttlCheck(m);
    if (e.length()) { reply(false, "RTTTL: " + e); return; }
    if (beeper.present()) beeper.playRtttl(m);
    if (alerts.slaves) verbund.beepSlaves(BEEP_INFO, m);
    reply(true, beeper.active() ? "aktiver Summer: nur der Rhythmus" : "spielt");
    return;
  }
  if (doc["play"].is<const char*>()) {
    uint8_t p = beepFromName(doc["play"].as<String>());
    if (!p) { reply(false, "Ton: info / ok / fehler / stoerung / alarm"); return; }
    bool viaSlaves = alerts.slaves && verbund.role == ROLE_MASTER && verbund.slaves.size();
    if (!beeper.present() && !viaSlaves) {
      reply(false, hw.buzzer >= 0 ? String("Summer an GPIO ") + hw.buzzer + " liess sich nicht einrichten" : String("kein Summer eingestellt (Hardware)"));
      return;
    }
    if (alerts.sound) alerts.sound(p);
    reply(true, beeper.present() ? String("GPIO ") + beeper.gpio() : String("nur an den Slaves (hier kein Summer)"));
    return;
  }
  String err = alerts.fromJson(doc.as<JsonVariantConst>());
  reply(!err.length(), err);
}

// Hardware: {"action":"test","sec":20,"rotate":90,"mirror":false,"reverse":false}  Testbild (Ausrichtung nur probeweise)
//           {"action":"save","modules":12,"rotate":0,...,"sck":19}                  speichern (Neustart bei Modulen/Pins)
//           {"action":"reset"}                                                      Werkseinstellung aus config.h
void WebUi::handleHw() {
  JsonDocument doc;
  if (!bodyJson(server, doc)) { reply(false, "kein JSON"); return; }
  String a = doc["action"] | "save";
  if (a == "test") {
    int sec = constrain((int)(doc["sec"] | 20), 0, 120);
    int rot = doc["rotate"] | hw.rotate;
    if (rot != 0 && rot != 90 && rot != 180 && rot != 270) { reply(false, "Drehung: 0 / 90 / 180 / 270"); return; }
    d.orientation(rot, doc["mirror"] | hw.mirror, doc["reverse"] | hw.reverse);
    g_testUntil = sec ? millis() + sec * 1000UL : 0;
    if (!g_testUntil) d.orientation(hw.rotate, hw.mirror, hw.reverse);
    reply(true);
    return;
  }
  if (a == "trim") {                             // Schieberegler: nur anzeigen, gespeichert wird mit "save"
    d.trim(constrain((int)(doc["trim"] | (int)hw.trim), -8, 8));
    JsonDocument r;
    r["ok"] = true;
    r["bright_now"] = d.curBrightness();
    r["bright_hw"] = d.hwBrightness();
    String s;
    serializeJson(r, s);
    server.send(200, "application/json", s);
    return;
  }
  if (a == "reset") {
    hw.reset();
    hw.save();
    reply(true, "Werkseinstellung, Neustart");
    restartAt = millis() + 800;
    return;
  }
  bool restart = false;
  bool restartNow = doc["restart"] | true;       // Web-UI: false -> Neustart spaeter per Knopf
  String err = hw.fromJson(doc.as<JsonVariantConst>(), restart);
  if (err.length()) { reply(false, err); return; }
  g_testUntil = 0;
  d.orientation(hw.rotate, hw.mirror, hw.reverse);
  d.trim(hw.trim);
  if (hw.buzzer != beeper.gpio() || hw.buzType != beeper.type()) {   // Summer ohne Neustart umhaengen
    beeper.end();
    beeper.begin(hw.buzzer, hw.volume, hw.buzType);
  }
  beeper.setVolume(hw.volume);
  verbund.myLed = hw.led;                        // Slave meldet die Farbe gleich im naechsten Beacon
  if (!restartNow) {
    if (restart) needRestart("Hardware");
    replySaved(restart);
    return;
  }
  reply(true, restart ? "gespeichert, Neustart" : "gespeichert");
  if (restart) restartAt = millis() + 800;
}

// Einstellungen (WLAN, Antenne, MQTT) - Passwoerter werden nie zurueckgegeben
void WebUi::handleSettingsGet() {
  JsonDocument doc;
  settings.toJson(doc["cfg"].to<JsonObject>());
  JsonObject i = doc["info"].to<JsonObject>();
  i["version"] = FW_VERSION;
  i["build"] = fwBuildText();
  i["mac"] = WiFi.macAddress();
  i["ip"] = net.wifiOk() ? WiFi.localIP().toString() : String("");
  i["ssid"] = net.wifiOk() ? WiFi.SSID() : String("");
  i["rssi"] = net.wifiOk() ? WiFi.RSSI() : 0;
  i["channel"] = net.wifiOk() ? WiFi.channel() : 0;
  i["ap"] = net.apActive();
  i["ap_name"] = net.apName();
  i["mqtt"] = net.mqttOk();
  i["restart_pending"] = pendingRestart;         // gespeichert, wirkt nach Neustart
  i["uptime"] = millis() / 1000;
  i["heap"] = ESP.getFreeHeap();
  i["heap_min"] = ESP.getMinFreeHeap();          // kleinster freier Heap seit dem Start
  diagJson(i["diag"].to<JsonObject>());
  float t = temperatureRead();                   // Chiptemperatur in °C (NaN, wenn der Sensor nicht will)
  if (t == t) i["temp"] = t;                     // t == t ist nur bei NaN falsch
  i["load"] = g_loopLoad;
  JsonObject lp = i["load_parts"].to<JsonObject>();
  for (int k = 0; k < LOAD_PARTS; k++) lp[LOAD_NAMES[k]] = roundf(g_loadPart[k] * 10) / 10;
  i["load_max_ms"] = roundf(g_loopMaxMs * 10) / 10;
  i["fps"] = roundf(g_fps * 10) / 10;
  i["chip"] = mcuName(BOARD_MCU);
  i["cpu_mhz"] = getCpuFrequencyMhz();
  String s;
  serializeJson(doc, s);
  server.send(200, "application/json", s);
}

void WebUi::handleSettingsPost() {
  JsonDocument doc;
  if (!bodyJson(server, doc)) {
    reply(false, "kein JSON");
    return;
  }
  // "restart":false (Web-UI, speichert automatisch): nur speichern, MQTT gleich neu verbinden,
  // WLAN-Aenderungen wirken nach dem naechsten Neustart. Ohne den Parameter wie frueher: Neustart.
  bool restartNow = (doc["reset"] | false) || (doc["restart"] | true);
  Settings before = settings;
  if (doc["reset"] | false) {
    settings.reset();
  } else {
    String err = settings.fromJson(doc.as<JsonVariantConst>());
    if (err.length()) {
      reply(false, err);
      return;
    }
  }
  settings.save();
  bool wifiCh = settings.ssid != before.ssid || settings.pass != before.pass || settings.host != before.host ||
                settings.extAnt != before.extAnt;
  bool mqttCh = settings.mqttHost != before.mqttHost || settings.mqttPort != before.mqttPort ||
                settings.mqttUser != before.mqttUser || settings.mqttPass != before.mqttPass ||
                settings.mqttBase != before.mqttBase;
  net.settingsChanged(mqttCh && !restartNow);
  if (restartNow) {
    Serial.println("[web] Einstellungen gespeichert, Neustart");
    reply(true, "Gespeichert - Neustart");
    restartAt = millis() + 1000;               // Antwort erst noch rausschicken
    return;
  }
  Serial.printf("[web] Einstellungen gespeichert%s%s\n", wifiCh ? ", WLAN nach Neustart" : "", mqttCh ? ", MQTT neu" : "");
  if (wifiCh) needRestart("WLAN");
  replySaved(wifiCh);
}

// Dienste: Konfiguration + Icon-Bitmaps fuer die Vorschau im Browser
void WebUi::handleServicesGet() {
  JsonDocument doc;
  app.servicesJson(doc.to<JsonObject>());
  doc["max"] = MAX_SERVICES;
  doc["max_pages"] = MAX_PAGES;
  doc["max_per_page"] = MAX_PER_PAGE;
  icons::listJson(doc["icons"].to<JsonObject>());
  String s;
  serializeJson(doc, s);
  server.send(200, "application/json", s);
}

void WebUi::handleServicesPost() {
  JsonDocument doc;
  if (!bodyJson(server, doc)) {
    reply(false, "kein JSON");
    return;
  }
  if (doc["reset"] | false) {
    app.resetServices();
    reply(true, "Werkseinstellung geladen");
    return;
  }
  String err = app.setServices(bodyRaw(server));
  reply(err.length() == 0, err);
}

// ------------------------------------------------------------- Firmware-Upload
void WebUi::handleUploadData() {
  HTTPUpload& up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    uploadErr = "";
    uploadOk = false;
    uploadAuth = authOk();
    if (!uploadAuth) return;
    Serial.printf("[web] Update: %s\n", up.filename.c_str());
    otaActive = true;
    lastPct = -1;
    progress("Update", 0);
    if (!Update.begin(UPDATE_SIZE_UNKNOWN)) uploadErr = Update.errorString();
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (!uploadAuth || uploadErr.length()) return;
    if (Update.write(up.buf, up.currentSize) != up.currentSize) {
      uploadErr = Update.errorString();
      return;
    }
    size_t len = server.clientContentLength();
    if (len) progress("Update", (int)(up.totalSize * 100ULL / len));
  } else if (up.status == UPLOAD_FILE_END) {
    if (!uploadAuth || uploadErr.length()) return;
    if (Update.end(true)) uploadOk = true;
    else uploadErr = Update.errorString();
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    Update.abort();
    uploadErr = "Upload abgebrochen";
  }
}

void WebUi::handleUploadDone() {
  if (!uploadAuth) {
    server.requestAuthentication(BASIC_AUTH, "Statusdisplay");
    return;
  }
  if (!uploadOk) {
    if (!uploadErr.length()) uploadErr = "keine Datei empfangen";
    Serial.printf("[web] Update fehlgeschlagen: %s\n", uploadErr.c_str());
    otaActive = false;
    reply(false, uploadErr);
    return;
  }
  reply(true, "Update ok, Neustart");
  progress("Neustart", 100);
  Serial.println("[web] Update ok, Neustart");
  delay(500);
  ESP.restart();
}

// ------------------------------------------------------------- Anzeige waehrend Update
void WebUi::progress(const char* label, int pct) {
  pct = constrain(pct, 0, 100);
  if (pct == lastPct) return;
  lastPct = pct;
  d.clear();
  int x = d.text(label, 0) + 3;
  char p[6];
  snprintf(p, sizeof p, "%d%%", pct);
  int pw = d.textWidth(p, F3);
  int bw = d.W - x - pw - 3;
  if (bw > 4) {
    d.rect(x, 1, bw, 6);
    d.fillRect(x + 1, 2, (bw - 2) * pct / 100, 4);
  }
  d.textRight(p, d.W - 1, F3);
  d.show();
}
