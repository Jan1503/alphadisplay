# Alphadisplay

[![Build](https://github.com/Jan1503/alphadisplay/actions/workflows/build.yml/badge.svg)](https://github.com/Jan1503/alphadisplay/actions/workflows/build.yml)

A Bluetooth speaker with an 80-character, 16-segment LED display. It shows a live
spectrum while music plays, the track title when a new song starts, and a clock when
nothing is playing. The display was hand-wired in 2009 and now runs on an ESP32.

![The display on the wall, showing time and date](docs/photos/on-the-wall.jpg)

| | |
|---|---|
| ![Spectrum of the music](docs/photos/spectrum.jpg) | ![The display waiting for a Bluetooth connection](docs/photos/waiting-for-bluetooth.jpg) |
| ![Boot screen](docs/photos/boot-screen.jpg) | ![Clock with date](docs/photos/clock.jpg) |

## Features

- **Bluetooth audio** (A2DP) played through a MAX98357A I2S amplifier
- **Eight visuals** that take turns: bars, mirrored bars, waveform, dancing peaks, bass rings,
  a stereo level meter, a waterfall and fireworks on the beat
- **Seven screensavers** without music: Matrix rain, starfield, snake, fire, Game of Life,
  a big clock and animated ASCII art
- **Weather** with animated pictures, wind, humidity, the next 16 hours and three days
- **News**: the headlines of ZEIT ONLINE, scrolling upwards
- **English or German** texts on the display and in the web UI
- **Volume display** when the phone changes the volume
- **Night mode** that dims the display or turns it off
- **Track info** with title, artist and album; long texts scroll, umlauts and accents are converted
- **Track position** with a progress bar, and previous, play/pause and next in the web UI
- **Album cover** in the web UI, sent by the phone over Bluetooth if it supports that (AVRCP 1.6)
- **Alarm clock** with weekdays, snooze and a chime from the speaker
- **Messages** from other devices, sent with a simple HTTP request
- **Updates over WiFi** that fall back to the previous version if the new one fails
- **Text effects**: a boot animation, a "decrypt" transition between screens and titles that flip in
  like on a departure board
- **Web UI** for brightness (also of the LED on the TinyPICO), visuals, clock and a custom ticker text
- **Flicker-free**: 125 Hz refresh with hardware SPI and light pulses timed by the RMT unit

![Screensavers and visuals, rendered from the firmware code](docs/effects.gif)

<img src="docs/web-ui.png" alt="Web UI with brightness, visuals and ticker settings" width="300">

## Hardware

![The display without its front panel, with speaker, amplifier and TinyPICO at the bottom](docs/photos/hardware.jpg)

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

### Front panel

![New front panel with the speaker grille](case/alphadisplay-front.png)

The front is a sheet of red transparent acrylic, PLEXIGLAS GS 3C01, 3 mm. It is
253.5 × 179.5 mm and screwed onto the wooden frame with ten 3 mm countersunk screws. The
LEDs shine through the sheet; it has no window. A grille of 39 holes, 3 mm across with
1.5 mm of material in between, covers the 45 × 25 mm opening of the speaker at the bottom left.
A mirrored grille at the bottom right lets heat out of the ESP32 and the amplifier.

The screw holes were drilled by hand in 2009, so their positions were measured one by one
with calipers from the edges of the old panel. [`case/front_panel.py`](case/front_panel.py) writes all files:

| File | Use |
|---|---|
| [`alphadisplay-front.dxf`](case/alphadisplay-front.dxf) | For a cutting service, in mm with real circles |
| [`alphadisplay-front.svg`](case/alphadisplay-front.svg) | For LightBurn: holes in red, outline in blue (cut it last) |
| [`alphadisplay-front-paper.pdf`](case/alphadisplay-front-paper.pdf) | 1:1 template on A4 landscape, to check the holes on the old panel |
| [`grille-test.svg`](case/grille-test.svg) | 60 × 40 mm test piece with only the grille |

1. Print the PDF at 100 % (actual size), check the 100 mm bar, and lay it on the old
   panel, front up: the screw holes have to sit on the old ones.
2. Cut the panel. All sizes are nominal; with your own laser, set the kerf offset in
   LightBurn. A blue diode laser cuts red acrylic but not clear or blue acrylic.
3. Countersink the ten screw holes from the front by hand, unless the cutting service
   does it.

![The new front panel, with the protective film still on](docs/photos/front-panel.jpg)

*Fresh from the laser: the scratches are in the protective film, not in the acrylic.*

To change the panel, edit the values at the top of the script and run
`python case/front_panel.py` (needs Pillow and ezdxf).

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

<img src="docs/photos/wifi-connected.jpg" alt="Display showing WIFI CONNECTED and the address" width="480">

**Good to know**

- Bluetooth and WiFi share one antenna. The device can only join a network while no music is
  playing, but an existing connection survives playback.
- The web UI has no login: anyone in your network can change the settings.
- The clock gets its time from the internet and is set to Central European time. Change
  `TIME_ZONE` in [`src/config.h`](src/config.h) for other zones.

## Weather

Search for your place under **Weather** in the web UI and choose it from the list. Without music, the
weather then takes turns with the clock and the screensavers. It comes from
[open-meteo.com](https://open-meteo.com) (no key needed), which gets the position of the place, rounded
to about 1 km, every 15 minutes, but not while music plays.

## News

Turn on **Show headlines** in the web UI (it is off at first). Without music, five headlines at a time
then take turns with the clock, the weather and the screensavers. The [feed of ZEIT ONLINE](https://newsfeed.zeit.de/index)
is loaded every 15 minutes, but not while music plays. The scroll speed can be set. The feed is in German, and one of the few that still
work without HTTPS, for which the ESP32 has too little memory left next to Bluetooth and WiFi. The
headlines belong to ZEIT ONLINE; this is meant for private use at home.

## Updating over WiFi

Open the web UI, choose `firmware.bin` under **Firmware** and press **Update**. The file is
attached to every [release](../../releases); your own builds end up in `.pio/build/tinypico/`.
It takes about half a minute; stop the music first.

The flash holds two versions. A new one is on trial until its web page has been reachable for a
while. If it crashes or hangs before that, the previous version comes back by itself.

> Devices with a firmware from before the partition table in [`partitions.csv`](partitions.csv)
> need one last upload over USB. Settings and WiFi credentials are kept.

## Sending messages

Any device in the network can run a text across the display:

```
curl -H "X-Alphadisplay: 1" --data-urlencode "text=Laundry is done" http://alphadisplay.local/api/message
```

The header is required, so that other web sites cannot send requests in your name. In the iPhone
Shortcuts app, use *Get Contents of URL* with method POST, the header and a form field `text`.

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
| `src/Weather.*` | Reads the forecast and draws its pages |
| `src/WeatherClient.*` | Loads the forecast |
| `src/News.*` | Reads the headlines and draws them |
| `src/NewsClient.*` | Loads the headlines |
| `src/HttpGet.*` | Plain HTTP request that does not block |
| `src/Language.h` | Switches between English and German texts |
| `src/BoardLed.h` | RGB LED on the TinyPICO |
| `src/Alarm.*` | Alarm time and chime |
| `src/CoverArt.*` | Requests and collects the album cover |
| `src/Progress.h` | Track position between the reports of the phone |
| `src/Net.*`, `src/WebPage.h` | WiFi management, web UI and updates |
| `src/Settings.cpp`, `src/State.h` | Stored settings and state shared between tasks |
| `src/main.cpp` | Bluetooth callbacks and the UI task |
| `tools/` | Build steps: free fast memory (IRAM), version number |
| `case/` | Front panel: cutting files and the script that makes them |
| `legacy/` | Firmware from 2009 and 2023, and photos of the 2009 build |

### Tests

`Canvas`, `Spectrum`, `Effects`, `Visuals`, `Savers`, `Weather`, `News` and `Alarm` do not depend on the hardware and are tested on a PC.
Run `pio run` once to fetch the libraries, then:

```
g++ -std=c++17 -I.pio/libdeps/tinypico/arduinoFFT/src test/host/logic_test.cpp src/Canvas.cpp src/Spectrum.cpp src/Effects.cpp src/Savers.cpp src/Visuals.cpp src/Alarm.cpp src/CoverArt.cpp src/Weather.cpp src/News.cpp .pio/libdeps/tinypico/arduinoFFT/src/arduinoFFT.cpp -o logic_test
./logic_test
```

## History

![The display in 2009](docs/demo-2009.gif)

- **2009:** Display built by hand on perfboard, driven by an ATmega32 with firmware in BASCOM Basic
- **2023:** First ESP32 firmware with Bluetooth audio
- **2026:** Rewrite with a new display driver, new effects and a web UI

More photos and the old source code are in [`legacy/`](legacy/README.md).

## License

[GPL-3.0](LICENSE). The font table comes from Adafruit, see [THIRD_PARTY.md](THIRD_PARTY.md).

## Built with

[ESP32-A2DP](https://github.com/pschatzmann/ESP32-A2DP),
[arduino-audio-tools](https://github.com/pschatzmann/arduino-audio-tools),
[arduinoFFT](https://github.com/kosme/arduinoFFT) and
[pioarduino](https://github.com/pioarduino/platform-espressif32)
