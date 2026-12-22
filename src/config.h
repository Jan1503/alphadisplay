#pragma once
#include <stdint.h>

// ---- Pins (TinyPICO) --------------------------------------------------------
constexpr int PIN_DISP_DATA = 19;
constexpr int PIN_DISP_CLK = 21;
constexpr int PIN_DISP_STROBE = 22;
constexpr int PIN_DISP_OE = 23;  // aktiv low

constexpr int PIN_I2S_AMP_DATA = 15;
constexpr int PIN_I2S_AMP_BCK = 5;
constexpr int PIN_I2S_AMP_WS = 4;

// ---- Bluetooth --------------------------------------------------------------
constexpr char BT_DEVICE_NAME[] = "Alphadisplay";

// ---- Anzeige ----------------------------------------------------------------
// A6276: max. 10 MHz in Kaskade, aber VIH = 3,5 V bei 5 V Versorgung. Die 3,3 V
// des ESP32 liegen knapp darunter, deshalb bewusst langsam. Die Anzeige ist beim
// Schieben dunkel (240 us bei 1 MHz), mehr Takt bringt also mehr Helligkeit.
constexpr uint32_t DISP_SPI_HZ = 1000000;
constexpr uint32_t DISP_SLOT_US = 1000;  // Zeit je Stelle, 8 Stellen -> 125 Hz
constexpr uint32_t DISP_SETTLE_US = 10;  // Dunkelpause vor dem Schieben
// Dunkelpause nach dem Stellenwechsel. UDN2981A: Abschaltzeit bis 10 us.
constexpr uint32_t DISP_GAP_US = 15;
// Gedimmt, weil das aktuelle Netzteil zu schwach ist; mit staerkerem bis 255.
constexpr uint8_t DISP_BRIGHTNESS = 80;  // 0..255

constexpr uint32_t UI_FRAME_MS = 20;  // 50 Bilder/s

// ---- Laufschrift ------------------------------------------------------------
constexpr uint32_t SCROLL_HOLD_MS = 2000;
constexpr uint32_t SCROLL_STEP_MS = 300;

// ---- Effekte ----------------------------------------------------------------
constexpr uint32_t DECRYPT_MS = 900;           // Dauer des Entschluesselns
constexpr uint32_t TITLE_MIN_MS = 5000;        // Titeleinblendung bei neuem Lied;
constexpr uint32_t TITLE_MAX_MS = 12000;       // lange Titel laufen einmal durch
constexpr uint32_t VISUAL_CHANGE_MS = 60000;   // Wechsel spaetestens nach dieser Zeit
constexpr uint32_t METADATA_SETTLE_MS = 250;   // Titel und Interpret kommen einzeln

// ---- Spektrum ---------------------------------------------------------------
// Automatische Pegelanpassung: Das lauteste Band der letzten Zeit ergibt den
// Vollausschlag. Werte an echter Musik eingemessen.
constexpr float SPEC_RANGE_DB = 36.0f;     // Anzeigebereich; kleiner = zappeliger
constexpr float SPEC_AGC_FALL_DB = 1.5f;   // Nachregeln bei leiser Musik, dB/s
constexpr float SPEC_AGC_START_DB = -20.0f;
constexpr float SPEC_AGC_MIN_DB = -40.0f;  // Grenze, damit Rauschen klein bleibt
constexpr float SPEC_TILT_DB = 0.8f;     // Anhebung je Band Richtung Hoehen
constexpr float BAR_FALL_PER_S = 30.0f;  // Stufen pro Sekunde
constexpr float PEAK_FALL_PER_S = 12.0f;
constexpr uint32_t PEAK_HOLD_MS = 500;
