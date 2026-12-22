// Alphadisplay: Bluetooth-Lautsprecher mit alphanumerischer 16x5-Anzeige.
//
// Kern 0: Bluetooth-Stack, liefert Audio an I2S und in den Ringpuffer
// Kern 1: Anzeige-Interrupt und der UI-Task, der als einziger zeichnet
#include <Arduino.h>

#include "AudioTools.h"
#include "BluetoothA2DPSink.h"

#include <atomic>

#include "AlphaDisplay.h"
#include "Canvas.h"
#include "Effects.h"
#include "Spectrum.h"
#include "config.h"

namespace {

I2SStream i2s;
// Ausgang erst in setup() setzen: a2dp(i2s) wuerde hier abstuerzen, weil der
// Allocator der AudioTools noch nicht initialisiert ist.
BluetoothA2DPSink a2dp;
AlphaDisplay display;
Spectrum spectrum;
Waveform waveform;
Canvas canvas;

// ---- Austausch zwischen Bluetooth und UI ------------------------------------

std::atomic<bool> connected{false};
std::atomic<bool> playing{false};

// Die letzten Mono-Samples. Nur der Bluetooth-Task schreibt.
constexpr uint32_t RING_SIZE = 4096;
static_assert((RING_SIZE & (RING_SIZE - 1)) == 0 && RING_SIZE >= 2 * FFT_SIZE, "RING_SIZE");
int16_t ring[RING_SIZE];
std::atomic<uint32_t> ringHead{0};

enum { TITLE, ARTIST, ALBUM, TRACK_FIELDS };
constexpr size_t TRACK_TEXT = 128;
struct Track {
  char text[TRACK_FIELDS][TRACK_TEXT];
};
Track sharedTrack = {};
std::atomic<uint32_t> trackVersion{0};
portMUX_TYPE trackLock = portMUX_INITIALIZER_UNLOCKED;

void setTrackField(int field, const char* text) {
  portENTER_CRITICAL(&trackLock);
  strlcpy(sharedTrack.text[field], text, TRACK_TEXT);
  portEXIT_CRITICAL(&trackLock);
  trackVersion++;
}

// ---- Bluetooth-Callbacks: nur Daten ablegen, nie blockieren -----------------

void onAudio(const uint8_t* data, uint32_t len) {
  const int16_t* pcm = reinterpret_cast<const int16_t*>(data);
  const uint32_t frames = len / 4;
  uint32_t head = ringHead.load(std::memory_order_relaxed);
  for (uint32_t i = 0; i < frames; i++) {
    ring[head++ & (RING_SIZE - 1)] = (pcm[2 * i] + pcm[2 * i + 1]) / 2;
  }
  ringHead.store(head, std::memory_order_release);
}

void onMetadata(uint8_t id, const uint8_t* value) {
  int field;
  switch (id) {
    case ESP_AVRC_MD_ATTR_TITLE: field = TITLE; break;
    case ESP_AVRC_MD_ATTR_ARTIST: field = ARTIST; break;
    case ESP_AVRC_MD_ATTR_ALBUM: field = ALBUM; break;
    default: return;
  }
  char text[TRACK_TEXT];
  toDisplayText(reinterpret_cast<const char*>(value), text, sizeof(text));
  setTrackField(field, text);
}

void onConnection(esp_a2d_connection_state_t state, void*) {
  if (state == ESP_A2D_CONNECTION_STATE_CONNECTED) {
    connected = true;
  } else if (state == ESP_A2D_CONNECTION_STATE_DISCONNECTED) {
    playing = false;
    connected = false;
    for (int f = 0; f < TRACK_FIELDS; f++) setTrackField(f, "");
  }
}

void onAudioState(esp_a2d_audio_state_t state, void*) {
  playing = state == ESP_A2D_AUDIO_STATE_STARTED;
}

// ---- Bildschirme ------------------------------------------------------------

using Screen = const char* const[ROWS];

Screen SCREEN_WELCOME = {"* ALPHADISPLAY *", "* ------------ *", "* (c) J.R.W. 2023 *",
                         "* BT-STACK 3.00 *", "* FIRMWARE 4.00 *"};
Screen SCREEN_WAITING = {"* CONNECT YOUR *", "* DEVICE USING *", "* BLUETOOTH.....*",
                         "* ------------ *", "* WAITING.......*"};
Screen SCREEN_CONNECTED = {"*  CONNECTION  *", "*  SUCCESSFUL  *", "* ------------ *",
                           "*   READY TO   *", "*     PLAY     *"};
Screen SCREEN_LOST = {"*  CONNECTION  *", "*     LOST     *", "* ------------ *",
                      "*    TRY TO    *", "*  RECONNECT... *"};

// shift > 0 schiebt den Bildschirm um so viele Zeilen nach oben hinaus
void drawScreen(Screen& screen, int shift = 0) {
  canvas.clear();
  for (int row = 0; row + shift < ROWS; row++) canvas.drawText(row, screen[row + shift]);
}

struct TrackView {
  uint16_t cells[TRACK_FIELDS][TRACK_TEXT];
  int count[TRACK_FIELDS] = {};
  uint32_t startMs = 0;

  void restart() { startMs = millis(); }

  // Liefert true, wenn ein neuer Text uebernommen wurde.
  bool update() {
    static uint32_t applied = 0;
    static uint32_t seen = 0;
    static uint32_t seenMs = 0;
    static Track current = {};
    static Track incoming;

    const uint32_t version = trackVersion;
    if (version != seen) {
      seen = version;
      seenMs = millis();
    }
    if (version == applied || millis() - seenMs < METADATA_SETTLE_MS) return false;
    applied = version;
    portENTER_CRITICAL(&trackLock);
    incoming = sharedTrack;
    portEXIT_CRITICAL(&trackLock);

    bool changed = false;
    for (int f = 0; f < TRACK_FIELDS; f++) {
      if (strcmp(incoming.text[f], current.text[f]) == 0) continue;
      changed = true;
      count[f] = layoutText(incoming.text[f], cells[f], TRACK_TEXT);
    }
    current = incoming;
    if (changed) restart();
    return changed;
  }

  bool empty() const { return !count[TITLE] && !count[ARTIST] && !count[ALBUM]; }

  // Zeit, bis der laengste Text einmal ganz zu lesen war
  uint32_t readMs() const {
    int longest = 0;
    for (int n : count) longest = max(longest, n);
    const uint32_t ms = longest > COLS ? SCROLL_HOLD_MS + (longest - COLS + 3) * SCROLL_STEP_MS : 0;
    return constrain(ms, TITLE_MIN_MS, TITLE_MAX_MS);
  }

  void draw() const {
    canvas.clear();
    const uint32_t elapsed = millis() - startMs;
    for (int f = 0; f < TRACK_FIELDS; f++) {
      canvas.drawCells(f, cells[f], count[f],
                       scrollOffset(count[f], elapsed, SCROLL_HOLD_MS, SCROLL_STEP_MS));
    }
  }
} trackView;

// ---- Visualisierungen -------------------------------------------------------

enum class Visual { Bars, Mirror, Wave, Dots, Count };

void drawVisual(Visual visual, uint32_t dtMs) {
  static int16_t samples[FFT_SIZE];
  static uint32_t lastHead = 0;
  static uint32_t idleMs = 0;

  const uint32_t head = ringHead.load(std::memory_order_acquire);
  if (head != lastHead) {
    lastHead = head;
    idleMs = 0;
    for (int i = 0; i < FFT_SIZE; i++) {
      samples[i] = ring[(head - FFT_SIZE + i) & (RING_SIZE - 1)];
    }
    // Das Spektrum laeuft immer mit, damit Pegel und Spitzen beim Wechsel passen
    spectrum.analyze(samples);
    if (visual == Visual::Wave) waveform.analyze(samples, FFT_SIZE);
  } else if ((idleMs += dtMs) > 100) {
    spectrum.silence();  // Pakete kommen stossweise, erst nach 100 ms ist Ruhe
    waveform.silence();
  }
  spectrum.animate(dtMs);

  canvas.clear();
  switch (visual) {
    case Visual::Mirror: spectrum.draw(canvas, SpectrumStyle::Mirror); break;
    case Visual::Dots: spectrum.draw(canvas, SpectrumStyle::Dots); break;
    case Visual::Wave: waveform.draw(canvas); break;
    default: spectrum.draw(canvas, SpectrumStyle::Bars); break;
  }
}

// ---- Ablauf -----------------------------------------------------------------

enum class Scene { None, Waiting, Lost, Connected, Track, Title, Visual };

void showWelcome() {
  const uint32_t start = millis();
  while (millis() - start < 3000) {
    drawScreen(SCREEN_WELCOME);
    decrypt(canvas, millis() - start, DECRYPT_MS);
    display.show(canvas);
    vTaskDelay(pdMS_TO_TICKS(UI_FRAME_MS));
  }
  for (int shift = 1; shift <= ROWS; shift++) {
    drawScreen(SCREEN_WELCOME, shift);
    display.show(canvas);
    vTaskDelay(pdMS_TO_TICKS(300));
  }
}

void uiTask(void*) {
  showWelcome();

  Scene scene = Scene::None;
  uint32_t sceneMs = 0;
  Visual visual = Visual::Bars;
  uint32_t visualMs = 0;
  bool wasConnected = false;
  bool wasPlaying = false;
  bool showLost = false;
  uint32_t lostMs = 0;
  bool showTitle = false;
  uint32_t busyUs = 0;
  uint32_t frames = 0;
  TickType_t wake = xTaskGetTickCount();

  const auto nextVisual = [&] {
    visual = static_cast<Visual>((static_cast<int>(visual) + 1) % static_cast<int>(Visual::Count));
    visualMs = millis();
  };

  for (;;) {
    const uint32_t startUs = micros();
    const uint32_t now = millis();
    const bool isConnected = connected;
    const bool isPlaying = isConnected && playing;
    const bool newTrack = trackView.update();

    if (wasConnected && !isConnected) {
      showLost = true;
      lostMs = now;
    }
    if (isConnected || now - lostMs >= 3000) showLost = false;
    if (isPlaying && !wasPlaying) {
      spectrum.reset();
      visualMs = now;
    }
    if (!isPlaying && wasPlaying) trackView.restart();
    wasConnected = isConnected;
    wasPlaying = isPlaying;

    if (!isPlaying) {
      showTitle = false;
    } else if (newTrack && !trackView.empty()) {
      showTitle = true;
    } else if (showTitle && now - trackView.startMs >= trackView.readMs()) {
      showTitle = false;
      nextVisual();  // jedes Lied bekommt eine andere Darstellung
    } else if (!showTitle && now - visualMs >= VISUAL_CHANGE_MS) {
      nextVisual();
    }

    Scene next;
    if (isPlaying) {
      next = showTitle ? Scene::Title : Scene::Visual;
    } else if (isConnected) {
      next = trackView.empty() ? Scene::Connected : Scene::Track;
    } else {
      next = showLost ? Scene::Lost : Scene::Waiting;
    }
    const bool showsTrack = next == Scene::Track || next == Scene::Title;
    if (next != scene || (newTrack && showsTrack)) {
      scene = next;
      sceneMs = now;
    }

    switch (scene) {
      case Scene::Visual: drawVisual(visual, UI_FRAME_MS); break;
      case Scene::Title:
      case Scene::Track: trackView.draw(); break;
      case Scene::Connected: drawScreen(SCREEN_CONNECTED); break;
      case Scene::Lost: drawScreen(SCREEN_LOST); break;
      default: drawScreen(SCREEN_WAITING); break;
    }
    if (scene != Scene::Visual) decrypt(canvas, now - sceneMs, DECRYPT_MS, sceneMs);

    busyUs += micros() - startUs;
    display.show(canvas);

    if (++frames == 500) {
      Serial.printf("UI: %lu us je Bild, Heap frei: %lu, Stack frei: %u\n",
                    static_cast<unsigned long>(busyUs / frames),
                    static_cast<unsigned long>(ESP.getFreeHeap()),
                    static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));
      frames = busyUs = 0;
    }
    vTaskDelayUntil(&wake, pdMS_TO_TICKS(UI_FRAME_MS));
  }
}

}  // namespace

void setup() {
  Serial.begin(115200);
  // setup() laeuft auf Kern 1, damit liegt auch der Anzeige-Interrupt dort.
  if (!display.begin()) Serial.println("Anzeige: Start fehlgeschlagen");
  xTaskCreatePinnedToCore(uiTask, "ui", 6144, nullptr, 2, nullptr, 1);

  auto config = i2s.defaultConfig(TX_MODE);
  config.sample_rate = 44100;  // wird vom Bluetooth-Stack angepasst
  config.channels = 2;
  config.bits_per_sample = 16;
  config.i2s_format = I2S_STD_FORMAT;  // MAX98357A (das "B" waere linksbuendig)
  config.pin_bck = PIN_I2S_AMP_BCK;
  config.pin_ws = PIN_I2S_AMP_WS;
  config.pin_data = PIN_I2S_AMP_DATA;
  i2s.begin(config);
  a2dp.set_output(i2s);

  // Vor der Lautstaerkeregelung, damit das Spektrum nicht davon abhaengt
  a2dp.set_raw_stream_reader(onAudio);
  a2dp.set_on_connection_state_changed(onConnection);
  a2dp.set_on_audio_state_changed(onAudioState);
  a2dp.set_avrc_metadata_callback(onMetadata);
  a2dp.set_avrc_metadata_attribute_mask(ESP_AVRC_MD_ATTR_TITLE | ESP_AVRC_MD_ATTR_ARTIST |
                                        ESP_AVRC_MD_ATTR_ALBUM);
  a2dp.set_auto_reconnect(false);
  a2dp.start(BT_DEVICE_NAME);
}

void loop() { vTaskDelete(nullptr); }
