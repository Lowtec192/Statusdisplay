// Board.h - Board-Profil: welche Pins es gibt, wie sie heissen, Standardbelegung
//
// Alles, was am Board haengt (Beschriftung der Stiftleisten, freie GPIOs, serielle
// Schnittstelle, HF-Schalter), steht nur hier. Die Firmware speichert intern weiter
// GPIO-Nummern; die Web-UI zeigt sie mit der Beschriftung des Boards ("D8 (GPIO 19)").
//
// Ein anderes Board anlegen:
//   1. unten einen neuen Block  #elif defined(BOARD_xxx)  mit eigener Pin-Tabelle anlegen
//   2. in config.h  #define BOARD_xxx  statt BOARD_XIAO_ESP32C6  setzen
// Nur Pins in BOARD_PINS lassen sich in der Web-UI waehlen.
#pragma once
#include <Arduino.h>

struct BoardPin {
  uint8_t gpio;
  const char* label;     // Beschriftung auf der Platine
};

#if defined(BOARD_XIAO_ESP32C6)
// ---------------------------------------------------------------- Seeed XIAO ESP32-C6
// GPIO 3/14 = Antennenschalter, 12/13 = USB, 9 = BOOT-Taste -> nicht an den Stiftleisten
#define BOARD_NAME "XIAO ESP32-C6"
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
// HF-Schalter: GPIO3 LOW = an, GPIO14 waehlt die Antenne (LOW intern, HIGH U.FL)
#define BOARD_RF_ENABLE 3
#define BOARD_RF_SELECT 14
#endif

#if !defined(BOARD_NAME)
#error "Kein Board-Profil gewaehlt: in config.h z.B. #define BOARD_XIAO_ESP32C6 vor #include \"Board.h\""
#endif

inline constexpr size_t BOARD_PIN_COUNT = sizeof(BOARD_PINS) / sizeof(BOARD_PINS[0]);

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
