// Backup.h - alle Einstellungen als eine JSON-Datei sichern und wiederherstellen
//
// Gesichert werden die eigenen NVS-Namensraeume (BACKUP_NS) vollstaendig mit Typ je Schluessel:
//   {"type":"statusdisplay-backup","version":1,"fw":"3.29","board":"XIAO ESP32-C6","created":"...",
//    "pins":[{"g":19,"l":"D8"},...],            // Pin-Tabelle des Quell-Boards
//    "nvs":{"hw":{"sck":["u8",19],...},"svc":{"cfg":["blob","<base64>"]},...}}
// Beim Wiederherstellen wird jeder enthaltene Namensraum zuerst geleert und dann exakt beschrieben.
// Kommt die Sicherung von einem anderen Board (z. B. C6 -> S3), werden die Pins der Hardware ueber die
// Beschriftung (D0..D10) umgerechnet; Pins ohne Gegenstueck fallen auf die Standardbelegung zurueck.
// Danach startet das Geraet neu.
#pragma once
#include <Arduino.h>
#include "Json.h"

// eigene Namensraeume (nicht: "diag" - Fehlerprotokoll des Geraets selbst)
static const char* const BACKUP_NS[] = {"net", "api", "auth", "sys", "ui", "hw", "sched", "svc", "app", "scenes",
                                        "pins", "rss", "icons", "link", "sens", "beep", "osm", "oupd", "klip", "wx", "waste", "btn", "mx"};
// Schluessel ("Bereich/Name"), die GPIO-Nummern sind (255 = keiner)
static const char* const BACKUP_PINS[] = {"hw/sck", "hw/mosi", "hw/cs", "hw/sda", "hw/scl", "hw/buz",
                                          "btn/p0", "btn/p1", "btn/p2", "btn/p3"};

// Sicherung als JSON (enthaelt Passwoerter: WLAN, MQTT, Web, API-Keys)
String backupJson();
// Wiederherstellen. withNet/withLink = WLAN bzw. Verbund-Kopplung uebernehmen.
// Rueckgabe: Fehlertext (leer = ok, dann muss neu gestartet werden); report: Hinweise (z. B. Pins umgerechnet)
String backupRestore(JsonVariantConst d, bool withNet, bool withLink, String& report);
