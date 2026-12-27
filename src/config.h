#pragma once
#include <stdint.h>

// ---- Pins (TinyPICO) --------------------------------------------------------
constexpr int PIN_DISP_DATA = 19;
constexpr int PIN_DISP_CLK = 21;
constexpr int PIN_DISP_STROBE = 22;
constexpr int PIN_DISP_OE = 23;  // active low

constexpr int PIN_I2S_AMP_DATA = 15;
constexpr int PIN_I2S_AMP_BCK = 5;
constexpr int PIN_I2S_AMP_WS = 4;

// RGB LED on the board
constexpr int PIN_LED_DATA = 2;
constexpr int PIN_LED_CLK = 12;
constexpr int PIN_LED_POWER = 13;  // active low
constexpr uint8_t LED_BRIGHTNESS = 50;  // default, percent

// ---- Bluetooth --------------------------------------------------------------
constexpr char BT_DEVICE_NAME[] = "Alphadisplay";

// Audio buffer: 10 x 512 frames = 116 ms. With WiFi on, packets arrive up to 81 ms late.
constexpr int AUDIO_BUFFERS = 10;
constexpr int AUDIO_BUFFER_FRAMES = 512;

// ---- WiFi -------------------------------------------------------------------
constexpr char HOST_NAME[] = "alphadisplay";  // http://alphadisplay.local
constexpr char SETUP_SSID[] = "Alphadisplay-cfg";
constexpr char TIME_ZONE[] = "CET-1CEST,M3.5.0,M10.5.0/3";

// ---- Display ----------------------------------------------------------------
// A6276: 10 MHz max. when cascaded, but VIH = 3.5 V at a 5 V supply. The ESP32's
// 3.3 V is slightly below that, so the clock is deliberately slow. The display is
// dark while shifting (240 us at 1 MHz), so a faster clock means more brightness.
constexpr uint32_t DISP_SPI_HZ = 1000000;
constexpr uint32_t DISP_SLOT_US = 1000;  // time per digit, 8 digits -> 125 Hz
constexpr uint32_t DISP_SETTLE_US = 10;  // blanking before shifting
// Blanking after the digit change. UDN2981A: turn-off takes up to 10 us.
constexpr uint32_t DISP_GAP_US = 15;
// Default, adjustable in the web UI. Dimmed because of a weak power supply.
constexpr uint8_t DISP_BRIGHTNESS = 80;  // 0..255

constexpr uint8_t NIGHT_BRIGHTNESS = 15;   // default for the night mode

constexpr uint32_t UI_FRAME_MS = 20;  // 50 frames/s

// ---- Scrolling text ---------------------------------------------------------
constexpr uint32_t SCROLL_HOLD_MS = 2000;
constexpr uint32_t SCROLL_STEP_MS = 300;

// ---- Effects ----------------------------------------------------------------
constexpr uint32_t DECRYPT_MS = 900;           // duration of the decrypt transition
constexpr uint32_t TITLE_MIN_MS = 5000;        // title overlay on a new track;
constexpr uint32_t TITLE_MAX_MS = 12000;       // long titles scroll through once
constexpr uint32_t VOLUME_MS = 2000;           // volume overlay
constexpr uint32_t METADATA_SETTLE_MS = 250;   // title and artist arrive separately

constexpr uint16_t VISUAL_CHANGE_S = 60;       // default time between visuals

// ---- Idle -------------------------------------------------------------------
constexpr uint32_t IDLE_AFTER_MS = 20000;      // then clock instead of hint or title
constexpr uint32_t CLOCK_MS = 30000;           // clock, weather and screensavers take turns
constexpr uint32_t SAVER_MS = 60000;
constexpr uint32_t SETUP_ALTERNATE_MS = 8000;  // alternates with the WiFi hint
constexpr uint32_t ADDRESS_MS = 10000;         // show the address after connecting
constexpr uint32_t TICKER_STEP_MS = 180;
constexpr uint32_t MESSAGE_STEP_MS = 140;
constexpr uint16_t NEWS_ROW_MS = 1300;         // default, adjustable in the web UI

// ---- Alarm ------------------------------------------------------------------
constexpr uint32_t ALARM_MS = 5 * 60000;    // stops by itself
constexpr uint32_t ALARM_MUSIC_MS = 10000;  // only a hint while music plays
constexpr uint32_t SNOOZE_MS = 9 * 60000;

// ---- Update -----------------------------------------------------------------
// A new firmware has to get its web page running within this time, otherwise
// the previous one comes back. Time with music does not count.
constexpr uint32_t UPDATE_TRIAL_MS = 10 * 60000;
constexpr uint32_t UPDATE_CONFIRM_MS = 30000;  // must run at least this long
constexpr uint32_t UPDATE_TIMEOUT_MS = 10000;  // without any data
constexpr uint8_t UPDATE_BRIGHTNESS = 20;      // writing the flash stalls the display

// ---- Spectrum ---------------------------------------------------------------
// Automatic level control: the loudest recent band defines full scale.
// Values tuned with real music.
constexpr float SPEC_RANGE_DB = 36.0f;     // displayed range; smaller = more nervous
constexpr float SPEC_AGC_FALL_DB = 1.5f;   // gain recovery for quiet music, dB/s
constexpr float SPEC_AGC_START_DB = -20.0f;
constexpr float SPEC_AGC_MIN_DB = -40.0f;  // limit that keeps noise small
constexpr float SPEC_TILT_DB = 0.8f;     // boost per band towards the treble
constexpr float BAR_FALL_PER_S = 30.0f;  // steps per second
constexpr float PEAK_FALL_PER_S = 12.0f;
constexpr uint32_t PEAK_HOLD_MS = 500;
