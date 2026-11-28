#pragma once
// Zentrale Einbindung von ArduinoJson inkl. Versionspruefung, damit eine
// falsche Bibliotheksversion eine klare Meldung statt hunderter Folgefehler gibt.
#include <ArduinoJson.h>

#if !defined(ARDUINOJSON_VERSION_MAJOR) || ARDUINOJSON_VERSION_MAJOR < 7
#error "Statusdisplay braucht ArduinoJson 7.x - bitte im Bibliotheksverwalter 'ArduinoJson' (Benoit Blanchon) auf die neueste 7.x aktualisieren."
#endif

#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR < 3
#error "Statusdisplay braucht das ESP32-Boardpaket 3.x (Boardverwalter -> esp32 von Espressif)."
#endif
