// Board.h - Board-Profil: welche Pins es gibt, wie sie heissen, Standardbelegung
//
// Alles, was am Board haengt (Beschriftung der Stiftleisten, freie GPIOs, serielle
// Schnittstelle, Antenne), steht nur hier. Die Firmware speichert intern weiter
// GPIO-Nummern; die Web-UI zeigt sie mit der Beschriftung des Boards ("D8 (GPIO 19)").
//
// Das Profil waehlt sich SELBST nach dem Chip, fuer den gebaut wird (Board in der Arduino IDE):
//   ESP32-C6 (z.B. "ESP32C6 Dev Module" oder "XIAO_ESP32C6")  -> XIAO ESP32-C6
//   ESP32-S3 (z.B. "XIAO_ESP32S3")                             -> XIAO ESP32-S3
// Eine Firmware laeuft immer nur auf ihrem Chip (C6 = RISC-V, S3 = Xtensa).
//
// Ein anderes Board mit gleichem Chip: unten einen Block  #elif defined(BOARD_xxx)  anlegen, oben
// in die Auswahl aufnehmen und in config.h  #define BOARD_xxx  setzen - dann gilt es statt der Automatik.
// Nur Pins in BOARD_PINS lassen sich in der Web-UI waehlen.
#pragma once
#include <Arduino.h>

struct BoardPin {
  uint8_t gpio;
  const char* label;     // Beschriftung auf der Platine
};

// Chip-Kennung, geht im Beacon an den Master (Firmware-Verteilung nur an gleiche Chips).
// 0 = unbekannt: aeltere Firmware ohne Kennung lief nur auf dem C6.
#define MCU_ESP32C6 1
#define MCU_ESP32S3 2

// ---------------------------------------------------------------- Auswahl
#if !defined(BOARD_XIAO_ESP32C6) && !defined(BOARD_XIAO_ESP32S3)   // nichts von Hand gewaehlt
  #if defined(CONFIG_IDF_TARGET_ESP32C6)
    #define BOARD_XIAO_ESP32C6
  #elif defined(CONFIG_IDF_TARGET_ESP32S3)
    #define BOARD_XIAO_ESP32S3
  #endif
#endif

#if defined(BOARD_XIAO_ESP32C6)
// ---------------------------------------------------------------- Seeed XIAO ESP32-C6
// GPIO 3/14 = Antennenschalter, 12/13 = USB, 9 = BOOT-Taste -> nicht an den Stiftleisten
#if !defined(CONFIG_IDF_TARGET_ESP32C6)
#error "Profil XIAO ESP32-C6, aber in der Arduino IDE ist kein ESP32-C6-Board gewaehlt"
#endif
#define BOARD_NAME "XIAO ESP32-C6"
#define BOARD_MCU MCU_ESP32C6
#define BOARD_REL "c6"        // Kennung in release.json / Dateiname der Releases
inline constexpr BoardPin BOARD_PINS[] = {
  {0, "D0"}, {1, "D1"}, {2, "D2"}, {21, "D3"}, {22, "D4"}, {23, "D5"},
  {16, "D6"}, {17, "D7"}, {19, "D8"}, {20, "D9"}, {18, "D10"},
};
// Standardbelegung (config.h kann sie ueberschreiben)
#define BOARD_SCK    19      // D8
#define BOARD_MOSI   18      // D10
#define BOARD_CS     21      // D3
#define BOARD_SDA    22      // D4
#define BOARD_SCL    23      // D5
#define BOARD_BOOT    9      // BOOT-Taste
// Serial laeuft ohne "USB CDC On Boot" ueber UART0 = diese beiden Pins
#define BOARD_UART_TX 16     // D6
#define BOARD_UART_RX 17     // D7
// Chipantenne oder U.FL: GPIO3 LOW = HF-Schalter an, GPIO14 waehlt (LOW intern, HIGH U.FL)
#define BOARD_ANT_SELECT 1
#define BOARD_RF_ENABLE 3
#define BOARD_RF_SELECT 14

#elif defined(BOARD_XIAO_ESP32S3)
// ---------------------------------------------------------------- Seeed XIAO ESP32-S3
// Gleiche Beschriftung wie beim C6 -> dieselbe Verkabelung passt (D8 SCK, D10 MOSI, D3 CS, D4/D5 I2C).
// GPIO 19/20 = USB, 0 = BOOT-Taste, 21 = Benutzer-LED (beim Sense auch SD-Karte)
#if !defined(CONFIG_IDF_TARGET_ESP32S3)
#error "Profil XIAO ESP32-S3, aber in der Arduino IDE ist kein ESP32-S3-Board gewaehlt"
#endif
#define BOARD_NAME "XIAO ESP32-S3"
#define BOARD_MCU MCU_ESP32S3
#define BOARD_REL "s3"
inline constexpr BoardPin BOARD_PINS[] = {
  {1, "D0"}, {2, "D1"}, {3, "D2"}, {4, "D3"}, {5, "D4"}, {6, "D5"},
  {43, "D6"}, {44, "D7"}, {7, "D8"}, {8, "D9"}, {9, "D10"},
};
#define BOARD_SCK     7      // D8
#define BOARD_MOSI    9      // D10
#define BOARD_CS      4      // D3
#define BOARD_SDA     5      // D4
#define BOARD_SCL     6      // D5
#define BOARD_BOOT    0      // BOOT-Taste
#define BOARD_UART_TX 43     // D6
#define BOARD_UART_RX 44     // D7
// Nur U.FL (Antenne liegt bei und muss dran sein), kein Schalter
#define BOARD_ANT_SELECT 0
#endif

#if !defined(BOARD_NAME)
#error "Kein Board-Profil fuer diesen Chip: in Board.h eines anlegen und in config.h mit #define BOARD_xxx waehlen"
#endif

inline constexpr size_t BOARD_PIN_COUNT = sizeof(BOARD_PINS) / sizeof(BOARD_PINS[0]);

inline const char* mcuName(uint8_t c) {
  return c == MCU_ESP32S3 ? "ESP32-S3" : c == MCU_ESP32C6 ? "ESP32-C6" : "?";
}

// Liegt der GPIO an einer Stiftleiste des Boards?
inline bool boardPinOk(int gpio) {
  for (size_t i = 0; i < BOARD_PIN_COUNT; i++) if (BOARD_PINS[i].gpio == gpio) return true;
  return false;
}

// Beschriftung zum GPIO ("D8"), leer wenn unbekannt
inline const char* boardPinLabel(int gpio) {
  for (size_t i = 0; i < BOARD_PIN_COUNT; i++) if (BOARD_PINS[i].gpio == gpio) return BOARD_PINS[i].label;
  return "";
}

// Text fuer Meldungen: "D8 (GPIO 19)" bzw. "GPIO 5"
inline String boardPinName(int gpio) {
  const char* l = boardPinLabel(gpio);
  return *l ? String(l) + " (GPIO " + gpio + ")" : String("GPIO ") + gpio;
}

// Liste aller waehlbaren Pins fuer Meldungen: "D0..D10"
inline String boardPinRange() {
  return String(BOARD_PINS[0].label) + ".." + BOARD_PINS[BOARD_PIN_COUNT - 1].label;
}

// Ist der Pin gerade die serielle Schnittstelle (ohne USB CDC)?
inline bool boardUartPin(int gpio) {
#if defined(BOARD_UART_TX)
  return gpio == BOARD_UART_TX || gpio == BOARD_UART_RX;
#else
  (void)gpio;
  return false;
#endif
}
