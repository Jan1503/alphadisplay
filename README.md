# Alphadisplay

[![Build](https://github.com/Jan1503/alphadisplay/actions/workflows/build.yml/badge.svg)](https://github.com/Jan1503/alphadisplay/actions/workflows/build.yml)

A Bluetooth speaker with an 80-character, 16-segment LED display. It shows a live
spectrum while music plays, the track title when a new song starts, and a clock when
nothing is playing. The display was hand-wired in 2009 and now runs on an ESP32.

![All ten display modules running, 2009](legacy/photos/10-all-modules-running.jpg)

## Features

- **Bluetooth audio** (A2DP) played through a MAX98357A I2S amplifier
- **Eight visuals** that take turns: bars, mirrored bars, waveform, dancing peaks, bass rings,
  a stereo level meter, a waterfall and fireworks on the beat
- **Seven screensavers** without music: Matrix rain, starfield, snake, fire, Game of Life,
  a big clock and animated ASCII art
- **Volume display** when the phone changes the volume
- **Night mode** that dims the display or turns it off
- **Track info** with title, artist and album; long texts scroll, umlauts and accents are converted
- **Text effects**: a boot animation, a "decrypt" transition between screens and titles that flip in
  like on a departure board
- **Web UI** for brightness, visuals, clock and a custom ticker text
- **Flicker-free**: 125 Hz refresh from a timer interrupt and hardware SPI

![Screensavers and visuals, rendered from the firmware code](docs/effects.gif)

<img src="docs/web-ui.png" alt="Web UI with brightness, visuals and ticker settings" width="300">

## Hardware

| Part | Purpose |
|---|---|
| [TinyPICO](https://www.tinypico.com/) (ESP32-PICO-D4, 4 MB PSRAM) | Controller |
| MAX98357A | I2S DAC and amplifier |
| 40 × HDSP-A22C | Dual-digit 16-segment displays, 5 rows × 16 digits |
| 10 × A6276SA | 16-bit constant-current drivers for the segments |
| 10 × 74HC595 + 10 × UDN2981A | Digit selection and high-side drivers |

An ESP32-C3 or S3 will not work, because neither supports Bluetooth Classic, which A2DP needs.

| Display signal | GPIO | | I2S signal | GPIO |
|---|---|---|---|---|
| Data | 19 | | DIN | 15 |
| Clock | 21 | | BCLK | 5 |
| Strobe | 22 | | LRC | 4 |
| OE (active low) | 23 | | | |

### How the display is driven

Ten modules of eight digits share one chain of shift registers, 240 bits per digit.
The timer interrupt steps through the eight digits, 1 ms each.

Data is shifted only while the display is dark. On this board the LED currents
otherwise corrupt the chain from the third module on.

The default brightness is low (80 of 255) because of a weak power supply. With a
stronger one you can raise it in the web UI.

## Build and flash

You need PlatformIO Core 6.2 or newer. The easiest way to get it is the VS Code extension
**pioarduino IDE**. All library versions are pinned in [`platformio.ini`](platformio.ini).

```
pio run -t upload
pio device monitor
```

## WiFi setup

1. Without known WiFi credentials the device opens its own network, **Alphadisplay-cfg**.
   After about 20 seconds without music, the display shows its 8-digit key.
2. Join that network and open `http://192.168.4.1`.
3. Enter your WiFi name and password (2.4 GHz only). The display then shows the new address.
   `http://alphadisplay.local` usually works too.

**Good to know**

- Bluetooth and WiFi share one antenna. The device can only join a network while no music is
  playing, but an existing connection survives playback.
- The web UI has no login: anyone in your network can change the settings.
- The clock gets its time from the internet and is set to Central European time. Change
  `TIME_ZONE` in [`src/config.h`](src/config.h) for other zones.

## Code overview

| File | Content |
|---|---|
| `src/config.h` | Pins and all tunable values |
| `src/AlphaDisplay.*` | Multiplex driver (timer interrupt, SPI) |
| `src/Canvas.*` | Frame content, text layout, bars |
| `src/Spectrum.*` | FFT, dB scale, automatic level control |
| `src/Effects.*` | Boot animation, transitions, volume display, waveform |
| `src/Visuals.*` | Beat detection, rings, level meter, waterfall, fireworks |
| `src/Savers.*` | Screensavers |
| `src/Net.*`, `src/WebPage.h` | WiFi management and web UI |
| `src/Settings.cpp`, `src/State.h` | Stored settings and state shared between tasks |
| `src/main.cpp` | Bluetooth callbacks and the UI task |
| `tools/libc_time_to_flash.py` | Build step that frees fast memory (IRAM) |
| `legacy/` | Original 2023 firmware and photos of the 2009 build |

### Tests

`Canvas`, `Spectrum`, `Effects`, `Visuals` and `Savers` do not depend on the hardware and are tested on a PC.
Run `pio run` once to fetch the libraries, then:

```
g++ -std=c++17 -I.pio/libdeps/tinypico/arduinoFFT/src test/host/logic_test.cpp src/Canvas.cpp src/Spectrum.cpp src/Effects.cpp src/Savers.cpp src/Visuals.cpp .pio/libdeps/tinypico/arduinoFFT/src/arduinoFFT.cpp -o logic_test
./logic_test
```

## History

![The display in 2009](docs/demo-2009.gif)

- **2009:** Display built by hand on perfboard, with its own controller
- **2023:** First ESP32 firmware with Bluetooth audio
- **2026:** Rewrite with a new display driver, new effects and a web UI

More photos and the old source code are in [`legacy/`](legacy/README.md).

## Built with

[ESP32-A2DP](https://github.com/pschatzmann/ESP32-A2DP),
[arduino-audio-tools](https://github.com/pschatzmann/arduino-audio-tools),
[arduinoFFT](https://github.com/kosme/arduinoFFT) and
[pioarduino](https://github.com/pioarduino/platform-espressif32)
