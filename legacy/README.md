# Legacy

## 2009: the build

The first controller was a 40-pin AVR, an ATmega1284P, next to a Bluetooth module for the serial link.

### The first firmware

[`bascom-2009/`](bascom-2009/) holds the original source code, written in BASCOM-AVR Basic:

| File | Compiled for | Content |
|---|---|---|
| [`14Segment_v1.bas`](bascom-2009/14Segment_v1.bas) (February 2009) | ATmega32, pin-compatible with the ATmega1284P | Welcome screen, spiral animation, scrolling text, and an unfinished command line for serial or Bluetooth |
| [`14Segment_v2_I2C.bas`](bascom-2009/14Segment_v2_I2C.bas) (March 2009) | ATmega88 | Display controller only; receives text over I2C |

Personal details were removed and the files converted to UTF-8. BASCOM itself expects Windows-1252.

### Photos and video

[Video of the display in action](video-2009.mp4) (no sound)

| | |
|---|---|
| ![Driver chips hidden in the display sockets](photos/01-driver-chips-in-sockets.jpg)<br>Driver chips hidden in the display sockets | ![Wiring of the first module](photos/02-wiring-first-module.jpg)<br>Wiring of the first module |
| ![Wiring of the first module, overview](photos/03-wiring-first-module-overview.jpg)<br>Wiring of the first module, overview | ![First text: “Mahlzeit”](photos/04-first-text-mahlzeit.jpg)<br>First text: "Mahlzeit" |
| ![First module lit](photos/05-first-module-lit.jpg)<br>First module lit | ![First module from the front](photos/06-first-module-front.jpg)<br>First module from the front |
| ![Modules 1 to 4](photos/07-modules-1-to-4.jpg)<br>Modules 1 to 4 | ![Sockets for all ten modules](photos/08-sockets-for-10-modules.jpg)<br>Sockets for all ten modules |
| ![Back side with all modules wired](photos/09-wiring-all-modules.jpg)<br>Back side with all modules wired | ![All ten modules running](photos/10-all-modules-running.jpg)<br>All ten modules running |
| ![All ten modules running, second shot](photos/11-all-modules-running-2.jpg)<br>All ten modules running, second shot | ![Finished wiring](photos/12-finished-wiring.jpg)<br>Finished wiring |
| ![Acrylic front panel, still with its protective film](photos/13-acrylic-front-1.jpg)<br>Acrylic front panel, still with its protective film | ![Acrylic front panel, second shot](photos/14-acrylic-front-2.jpg)<br>Acrylic front panel, second shot |
| ![Wooden frame](photos/15-wooden-frame-1.jpg)<br>Wooden frame | ![Wooden frame, second shot](photos/16-wooden-frame-2.jpg)<br>Wooden frame, second shot |
| ![Splash screen (cropped)](photos/17-splash-screen-cropped.jpg)<br>Splash screen (cropped) | ![Behind the red acrylic panel](photos/18-red-acrylic-glass.jpg)<br>Behind the red acrylic panel |
| ![With the original ATmega1284P controller](photos/19-original-controller-board.jpg)<br>With the original ATmega1284P controller | ![With the ATmega1284P controller, second shot](photos/20-original-controller-board-2.jpg)<br>With the ATmega1284P controller, second shot |

The photos were resized, colour-corrected and stripped of metadata.

## 2023: the first ESP32 firmware

[`sketch-2023/`](sketch-2023/) holds the original Arduino sketch, written for Arduino core 2.0.6.
It is kept for reference only and does not compile with current versions of the core and libraries.
