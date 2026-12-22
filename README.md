# Alphadisplay

Bluetooth-Lautsprecher mit alphanumerischer Anzeige (5 Zeilen x 16 Stellen):
Spektrum bei Wiedergabe, sonst Titel, Interpret und Album.

## Hardware

- TinyPICO (klassischer ESP32; ein C3 oder S3 kann kein Bluetooth-A2DP)
- MAX98357A als I2S-Verstärker
- 40 x HDSP-A22C, je 8 Stellen an A6276SA + 74HC595 + UDN2981A

| Signal | GPIO | | Signal | GPIO |
|---|---|---|---|---|
| Anzeige Daten | 19 | | I2S DIN | 15 |
| Anzeige Takt | 21 | | I2S BCLK | 5 |
| Anzeige Strobe | 22 | | I2S LRC | 4 |
| Anzeige OE (aktiv low) | 23 | | | |

## Bauen und aufspielen

Benötigt PlatformIO Core ab 6.2, am einfachsten über die VS-Code-Erweiterung
„pioarduino IDE“. Alle Versionen stehen fest in `platformio.ini`.

```
pio run -t upload
pio device monitor
```

## Aufbau

| Datei | Inhalt |
|---|---|
| `src/config.h` | Pins, Helligkeit, Spektrum- und Laufschrift-Einstellungen |
| `src/AlphaDisplay.*` | Multiplex-Treiber: Timer-Interrupt und Hardware-SPI |
| `src/Canvas.*` | Bildinhalt, Text, Balken (ohne Hardware, testbar) |
| `src/Spectrum.*` | FFT, dB-Skala, Abfall und Spitzen (ohne Hardware, testbar) |
| `src/Effects.*` | Entschlüsseln-Übergang und Wellenform (ohne Hardware, testbar) |
| `src/main.cpp` | Bluetooth-Callbacks und UI-Task |
| `Sketch1/` | Originalstand von 2023 |

## Logiktests am PC

Mit einem beliebigen C++17-Compiler (GCC/Clang), nach einem `pio run`:

```
g++ -std=c++17 -I.pio/libdeps/tinypico/arduinoFFT/src test/host/logic_test.cpp src/Canvas.cpp src/Spectrum.cpp src/Effects.cpp .pio/libdeps/tinypico/arduinoFFT/src/arduinoFFT.cpp -o logic_test
```
