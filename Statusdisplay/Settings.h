// Settings.h - Netzwerk-Einstellungen (Web-UI -> Flash). config.h liefert nur die Werkseinstellung.
#pragma once
#include <Arduino.h>
#include "Json.h"

struct Settings {
  String ssid, pass;         // WLAN
  String host;               // Geraetename (mDNS, DHCP, MQTT-Client-ID)
  bool extAnt = false;       // externe Antenne (XIAO ESP32-C6)
  String mqttHost, mqttUser, mqttPass, mqttBase;
  uint16_t mqttPort = 1883;
  String apiKey;             // REST-API-Schluessel (leer = nur Benutzer/Passwort)
  // Zugang (eigener Bereich "auth": "WLAN & MQTT zuruecksetzen" laesst ihn in Ruhe)
  bool webAuth = true;       // Anmeldung verlangen
  String webUser, webPass;   // Web-UI + REST-API (Basic Auth); webPass >= 8 Zeichen = auch Setup-Hotspot
  String otaPass;            // Upload aus der Arduino IDE (leer = ohne)
  bool otaOn = true;         // Upload aus der Arduino IDE ueberhaupt erlauben (OTA)
  // Taeglicher Neustart (Bereich "sys") - seit 3.29 aus: der Speicherwaechter startet nur bei Bedarf neu
  bool dailyOn = false;
  int16_t dailyMin = 4 * 60; // Uhrzeit in Minuten nach Mitternacht
  bool dailyDark = true;     // nur, wenn das Display gerade aus ist (Zeitplan)
  // Web-Oberflaeche (Bereich "ui"): zufaelliges Hintergrundbild von picsum.photos, laedt der Browser
  bool uiBg = false;
  uint8_t uiBlur = 0;        // 0 = scharf, 1..10 (picsum ?blur=)
  bool uiGray = false;       // schwarz-weiss
  uint16_t uiChange = 60;    // neues Bild: 0 = bei jedem Seitenaufruf, sonst alle N Minuten
  uint8_t uiTrans = 30;      // Transparenz 0..100 %: wie stark das Bild durch Abdunklung und Karten scheint
  String uiPin;              // festes Bild (picsum-Seed), leer = wechselt

  void load();
  void save();
  void reset();                                  // Werkseinstellung aus config.h
  void toJson(JsonObject o) const;               // Passwoerter werden NICHT ausgegeben
  // Werte aus der Web-UI uebernehmen; leeres Passwortfeld = unveraendert. Gibt Fehlertext zurueck, leer = ok
  String fromJson(JsonVariantConst d);
  void newApiKey();                              // zufaelligen Schluessel erzeugen + speichern
  void clearApiKey();
  void resetAuth();                              // Zugang wie config.h (BOOT-Taste)
  void saveAuth();
  void saveSys();
  void sysJson(JsonObject o) const;
  String sysFromJson(JsonVariantConst d);
  void uiJson(JsonObject o) const;
  String uiFromJson(JsonVariantConst d);
  void authJson(JsonObject o) const;
  // Fehlertext, leer = ok; otaChanged: IDE-Passwort geaendert (wirkt erst nach Neustart)
  String authFromJson(JsonVariantConst d, bool& otaChanged);
};

extern Settings settings;
