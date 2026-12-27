// Alphadisplay: Bluetooth speaker with a 16x5 alphanumeric display.
//
// Core 0: Bluetooth stack, feeds audio to I2S and the ring buffer
// Core 1: display interrupt, the UI task (the only one that draws) and, in
//         loop(), WiFi and web UI
#include <Arduino.h>

#include "AudioTools.h"
#include "BluetoothA2DPSink.h"

#include <atomic>
#include <esp_coexist.h>
#include <time.h>

#include "Alarm.h"
#include "AlphaDisplay.h"
#include "BoardLed.h"
#include "Canvas.h"
#include "CoverArt.h"
#include "Effects.h"
#include "Font.h"
#include "Language.h"
#include "Net.h"
#include "NewsClient.h"
#include "Progress.h"
#include "Savers.h"
#include "Spectrum.h"
#include "State.h"
#include "Visuals.h"
#include "WeatherClient.h"
#include "config.h"

namespace app {
std::atomic<bool> connected{false};
std::atomic<bool> playing{false};
std::atomic<bool> nextVisual{false};
std::atomic<bool> nextSaver{false};
std::atomic<bool> weatherRequest{false};
std::atomic<bool> newsRequest{false};
std::atomic<bool> tickerRequest{false};
std::atomic<AlarmCommand> alarmCommand{AlarmCommand::None};
std::atomic<AlarmState> alarmState{AlarmState::Off};
}  // namespace app

namespace {

using app::connected;
using app::playing;
using app::TRACK_TEXT;

I2SStream i2s;
// Set the output in setup() only: a2dp(i2s) would crash here because the
// AudioTools allocator is not initialised yet.
class Receiver : public BluetoothA2DPSink {
 protected:
  // The library does not know covers
  void app_rc_ct_callback(esp_avrc_ct_cb_event_t event, esp_avrc_ct_cb_param_t* param) override;
} a2dp;
CoverArt cover;
AlphaDisplay display;
Spectrum spectrum;
Waveform waveform;
BeatDetector beats;
BassRings rings;
VuMeter vuMeter;
Waterfall waterfall;
Fireworks fireworks;
Canvas canvas;

// Internal memory is scarce next to WiFi and Bluetooth
void* allocLarge(size_t bytes) {
  void* p = heap_caps_calloc(1, bytes, MALLOC_CAP_SPIRAM);
  return p ? p : calloc(1, bytes);
}

// ---- Shared between Bluetooth and UI ----------------------------------------

// The latest mono samples. Only the Bluetooth task writes.
constexpr uint32_t RING_SIZE = 4096;
static_assert((RING_SIZE & (RING_SIZE - 1)) == 0 && RING_SIZE >= 2 * FFT_SIZE, "RING_SIZE");
int16_t* ring = nullptr;  // in PSRAM
std::atomic<uint32_t> ringHead{0};
// Loudest packet since the UI looked last, mean square, 1 = full scale
std::atomic<float> loudness[2];

std::atomic<uint8_t> volume{0};  // 0..127
std::atomic<uint32_t> volumeVersion{0};

enum { TITLE, ARTIST, ALBUM, TRACK_FIELDS };
struct Track {
  char text[TRACK_FIELDS][TRACK_TEXT];
};
Track sharedTrack = {};
std::atomic<uint32_t> trackVersion{0};
portMUX_TYPE trackLock = portMUX_INITIALIZER_UNLOCKED;
Progress progress;  // also behind trackLock

char sharedMessage[TICKER_TEXT] = "";  // also behind trackLock
std::atomic<uint32_t> messageVersion{0};

void setProgress(void (*change)(Progress&, uint32_t now, uint32_t value), uint32_t value = 0) {
  const uint32_t now = millis();
  portENTER_CRITICAL(&trackLock);
  change(progress, now, value);
  portEXIT_CRITICAL(&trackLock);
}

void setTrackField(int field, const char* text) {
  portENTER_CRITICAL(&trackLock);
  strlcpy(sharedTrack.text[field], text, TRACK_TEXT);
  portEXIT_CRITICAL(&trackLock);
  trackVersion++;
}

}  // namespace

void app::getTrack(char (&title)[TRACK_TEXT], char (&artist)[TRACK_TEXT]) {
  portENTER_CRITICAL(&trackLock);
  memcpy(title, sharedTrack.text[TITLE], TRACK_TEXT);
  memcpy(artist, sharedTrack.text[ARTIST], TRACK_TEXT);
  portEXIT_CRITICAL(&trackLock);
}

void app::preferWifi(bool wifi) {
  esp_coex_preference_set(wifi ? ESP_COEX_PREFER_WIFI : ESP_COEX_PREFER_BALANCE);
  if (!connected) a2dp.set_connectable(!wifi);
}

bool app::trackRunning() {
  portENTER_CRITICAL(&trackLock);
  const bool running = progress.running();
  portEXIT_CRITICAL(&trackLock);
  return playing && running;
}

bool app::getProgress(uint32_t& positionMs, uint32_t& durationMs) {
  const uint32_t now = millis();
  portENTER_CRITICAL(&trackLock);
  const Progress copy = progress;
  portEXIT_CRITICAL(&trackLock);
  positionMs = copy.at(now);
  durationMs = copy.durationMs;
  return copy.known();
}

void app::showMessage(const char* text) {
  char copy[TICKER_TEXT];
  copyUtf8(copy, text, sizeof(copy));
  portENTER_CRITICAL(&trackLock);
  memcpy(sharedMessage, copy, sizeof(copy));
  portEXIT_CRITICAL(&trackLock);
  messageVersion++;
}

uint32_t app::coverId() { return cover.id(); }
size_t app::copyCover(uint8_t* out, size_t size) { return cover.copy(out, size); }

void app::media(Media key) {
  if (!connected) return;
  switch (key) {
    case Media::Play: a2dp.play(); break;
    case Media::Pause: a2dp.pause(); break;
    case Media::Next: a2dp.next(); break;
    case Media::Previous: a2dp.previous(); break;
  }
}

namespace {

// ---- Bluetooth callbacks: only store data, never block ----------------------

void onAudio(const uint8_t* data, uint32_t len) {
  const int16_t* pcm = reinterpret_cast<const int16_t*>(data);
  const uint32_t frames = len / 4;
  uint32_t head = ringHead.load(std::memory_order_relaxed);
  int64_t sum[2] = {};
  for (uint32_t i = 0; i < frames; i++) {
    const int32_t left = pcm[2 * i], right = pcm[2 * i + 1];
    ring[head++ & (RING_SIZE - 1)] = (left + right) / 2;
    sum[0] += left * left;
    sum[1] += right * right;
  }
  for (int c = 0; frames && c < 2; c++) {
    const float power = static_cast<float>(sum[c]) / (32768.0f * 32768.0f * frames);
    if (power > loudness[c]) loudness[c] = power;
  }
  ringHead.store(head, std::memory_order_release);
}

void onMetadata(uint8_t id, const uint8_t* value) {
  int field;
  switch (id) {
    case ESP_AVRC_MD_ATTR_TITLE: field = TITLE; break;
    case ESP_AVRC_MD_ATTR_ARTIST: field = ARTIST; break;
    case ESP_AVRC_MD_ATTR_ALBUM: field = ALBUM; break;
    case ESP_AVRC_MD_ATTR_PLAYING_TIME:
      setProgress([](Progress& p, uint32_t, uint32_t ms) { p.durationMs = ms; },
                  strtoul(reinterpret_cast<const char*>(value), nullptr, 10));
      return;
    case ESP_AVRC_MD_ATTR_COVER_ART:
      Serial.printf("Cover: name '%s'\n", reinterpret_cast<const char*>(value));
      cover.handle(reinterpret_cast<const char*>(value));
      return;
    default: return;
  }
  char text[TRACK_TEXT];
  toDisplayText(reinterpret_cast<const char*>(value), text, sizeof(text));
  if (field == TITLE && strcmp(text, sharedTrack.text[TITLE]) != 0) cover.newTrack(millis());
  // Only this task writes the track, so it may read it without the lock. The
  // first title after connecting may already be half over.
  if (field == TITLE && sharedTrack.text[TITLE][0] && strcmp(text, sharedTrack.text[TITLE]) != 0) {
    setProgress([](Progress& p, uint32_t now, uint32_t) { p.newTrack(now); });
  }
  setTrackField(field, text);
}

void onConnection(esp_a2d_connection_state_t state, void*) {
  if (state == ESP_A2D_CONNECTION_STATE_CONNECTED) {
    connected = true;
  } else if (state == ESP_A2D_CONNECTION_STATE_DISCONNECTED) {
    playing = false;
    connected = false;
    cover.reset();
    setProgress([](Progress& p, uint32_t, uint32_t) { p = Progress(); });
    for (int f = 0; f < TRACK_FIELDS; f++) setTrackField(f, "");
  }
}

void onVolume(int value) {
  volume = constrain(value, 0, 127);
  volumeVersion++;
}

void onAudioState(esp_a2d_audio_state_t state, void*) {
  playing = state == ESP_A2D_AUDIO_STATE_STARTED;
  setProgress([](Progress& p, uint32_t now, uint32_t on) { p.run(on, now); }, playing);
}

void onPlayStatus(esp_avrc_playback_stat_t status) {
  setProgress([](Progress& p, uint32_t now, uint32_t on) { p.run(on, now); },
              status == ESP_AVRC_PLAYBACK_PLAYING);
}

void onPosition(uint32_t ms) {
  setProgress([](Progress& p, uint32_t now, uint32_t position) { p.report(position, now); }, ms);
}

void Receiver::app_rc_ct_callback(esp_avrc_ct_cb_event_t event, esp_avrc_ct_cb_param_t* param) {
  switch (event) {
    case ESP_AVRC_CT_COVER_ART_STATE_EVT: {
      const bool up = param->cover_art_state.state == ESP_AVRC_COVER_ART_CONNECTED;
      Serial.printf("Cover: link %s, reason %d\n", up ? "up" : "down", param->cover_art_state.reason);
      cover.link(up, millis());
      return;
    }
    case ESP_AVRC_CT_COVER_ART_DATA_EVT: {
      const auto& data = param->cover_art_data;
      const bool ok = data.status == ESP_BT_STATUS_SUCCESS;
      cover.data(ok, data.final, data.p_data, data.data_len);
      if (!ok || data.final) Serial.printf("Cover: transfer ended, status %d\n", data.status);
      return;
    }
    case ESP_AVRC_CT_REMOTE_FEATURES_EVT:
      Serial.printf("Cover: phone features %04x\n", param->rmt_feats.tg_feat_flag);
      if (param->rmt_feats.tg_feat_flag & ESP_AVRC_FEAT_FLAG_TG_COVER_ART) cover.supported();
      break;
    default: break;
  }
  BluetoothA2DPSink::app_rc_ct_callback(event, param);
}

// Asks the phone for the cover. Runs in the loop task.
void coverLoop() {
  constexpr uint16_t PACKET = 512;    // small, internal memory is scarce
  constexpr uint8_t TRANSACTION = 9;  // not used by the library
  if (!connected) return;
  char handle[CoverArt::HANDLE + 1];
  switch (cover.next(millis(), handle)) {
    case CoverArt::Action::None: break;
    case CoverArt::Action::Connect: esp_avrc_ct_cover_art_connect(PACKET); break;
    case CoverArt::Action::AskHandle:
      esp_avrc_ct_send_metadata_cmd(TRANSACTION, ESP_AVRC_MD_ATTR_COVER_ART);
      break;
    case CoverArt::Action::Load:
      esp_avrc_ct_cover_art_get_linked_thumbnail(reinterpret_cast<uint8_t*>(handle));
      break;
  }
}

// ---- Alarm sound ------------------------------------------------------------

// Bluetooth and the alarm never write at the same time: music silences the alarm.
// The task only exists while the alarm rings, internal memory is scarce.
std::atomic<bool> alarmSounding{false};

void alarmTask(void*) {
  constexpr int FRAMES = 256;
  int16_t* chunk = static_cast<int16_t*>(allocLarge(FRAMES * 4));
  uint32_t frame = 0;
  while (chunk && app::alarmState == app::AlarmState::Ringing && !playing) {
    renderChime(chunk, FRAMES, frame, i2s.audioInfo().sample_rate, settingsGet().alarmVolume / 100.0f);
    frame += FRAMES;
    if (i2s.write(reinterpret_cast<const uint8_t*>(chunk), FRAMES * 4) == 0) vTaskDelay(pdMS_TO_TICKS(20));
  }
  free(chunk);
  alarmSounding = false;
  vTaskDelete(nullptr);
}

void soundAlarm() {
  if (alarmSounding.exchange(true)) return;
  if (xTaskCreatePinnedToCore(alarmTask, "alarm", 3584, nullptr, 2, nullptr, 1) != pdPASS) alarmSounding = false;
}

// ---- Screens ----------------------------------------------------------------

using Screen = const char* const[ROWS];

// English, German
Screen SCREEN_WAITING[] = {{"* CONNECT YOUR *", "* DEVICE USING *", "* BLUETOOTH.... *",
                            "* ------------ *", "* WAITING...... *"},
                           {"* GERAET UEBER *", "*  BLUETOOTH   *", "* VERBINDEN.... *",
                            "* ------------ *", "* WARTE........ *"}};
Screen SCREEN_CONNECTED[] = {{"*  CONNECTION  *", "*  SUCCESSFUL  *", "* ------------ *",
                              "*   READY TO   *", "*     PLAY     *"},
                             {"*  VERBINDUNG  *", "* ERFOLGREICH  *", "* ------------ *",
                              "*  BEREIT ZUR  *", "*  WIEDERGABE  *"}};
Screen SCREEN_LOST[] = {{"*  CONNECTION  *", "*     LOST     *", "* ------------ *",
                         "*    TRY TO    *", "*  RECONNECT... *"},
                        {"*  VERBINDUNG  *", "*   VERLOREN   *", "* ------------ *",
                         "*  BITTE NEU   *", "* VERBINDEN.... *"}};

void drawScreen(Screen (&screen)[2]) {
  canvas.clear();
  for (int row = 0; row < ROWS; row++) canvas.drawText(row, screen[german][row]);
}

struct TrackView {
  uint16_t cells[TRACK_FIELDS][TRACK_TEXT];
  int count[TRACK_FIELDS] = {};
  uint32_t startMs = 0;

  void restart() { startMs = millis(); }

  // Returns true if a new text was taken over.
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

  // Time until the longest text could be read once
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

// ---- Visuals ----------------------------------------------------------------

enum class Visual { Bars, Mirror, Wave, Dots, Rings, Vu, Waterfall, Fireworks, Count };
static_assert(static_cast<int>(Visual::Count) == VISUAL_COUNT, "VISUAL_COUNT");

void drawVisual(Visual visual, uint32_t dtMs) {
  static int16_t* samples = static_cast<int16_t*>(allocLarge(FFT_SIZE * sizeof(int16_t)));
  static uint32_t lastHead = 0;
  static uint32_t idleMs = 0;

  const uint32_t head = ringHead.load(std::memory_order_acquire);
  if (head != lastHead) {
    lastHead = head;
    idleMs = 0;
    for (int i = 0; i < FFT_SIZE; i++) {
      samples[i] = ring[(head - FFT_SIZE + i) & (RING_SIZE - 1)];
    }
    // The spectrum always runs so that levels and peaks fit after a change
    spectrum.analyze(samples);
    if (visual == Visual::Wave) waveform.analyze(samples, FFT_SIZE);
    float bass = 0.0f;
    for (int b = 0; b < 3; b++) bass += powf(10.0f, spectrum.bandDb(b) * 0.1f);
    if (beats.update(bass, dtMs)) {
      if (visual == Visual::Rings) rings.beat();
      if (visual == Visual::Fireworks) fireworks.launch(head);
    }
    // Quiet passages get some rockets, too
    if (visual == Visual::Fireworks && fireworks.idleMs() > 1500 && spectrum.loudest() > 0) {
      fireworks.launch(head);
    }
  } else if ((idleMs += dtMs) > 100) {
    spectrum.silence();  // packets arrive in bursts, 100 ms without any means silence
    waveform.silence();
  }
  spectrum.animate(dtMs);
  const float left = loudness[0].exchange(0.0f), right = loudness[1].exchange(0.0f);

  canvas.clear();
  switch (visual) {
    case Visual::Mirror: spectrum.draw(canvas, SpectrumStyle::Mirror); break;
    case Visual::Dots: spectrum.draw(canvas, SpectrumStyle::Dots); break;
    case Visual::Wave: waveform.draw(canvas); break;
    case Visual::Rings: {
      const int bass = max(spectrum.height(0), max(spectrum.height(1), spectrum.height(2)));
      rings.animate(dtMs, static_cast<float>(bass) / BAR_STEPS);
      rings.draw(canvas);
      break;
    }
    case Visual::Vu:
      vuMeter.animate(dtMs, left, right);
      vuMeter.draw(canvas);
      break;
    case Visual::Waterfall: {
      int heights[COLS];
      for (int b = 0; b < COLS; b++) heights[b] = spectrum.height(b);
      waterfall.animate(dtMs, heights);
      waterfall.draw(canvas);
      break;
    }
    case Visual::Fireworks:
      fireworks.animate(dtMs);
      fireworks.draw(canvas);
      break;
    default: spectrum.draw(canvas, SpectrumStyle::Bars); break;
  }
}

// ---- Screensavers -----------------------------------------------------------

enum class Saver { Matrix, Stars, Snake, Fire, Life, Clock, Art, Count };
static_assert(static_cast<int>(Saver::Count) == SAVER_COUNT, "SAVER_COUNT");

struct SaverStage {
  MatrixRain matrix;
  Starfield stars;
  Snake snake;
  Fire fire;
  Life life;
  AsciiArt art;
  Saver saver = Saver::Art;  // the last one, so the list starts at the top

  // Starts the next saver of the bit mask, which must not be empty.
  void next(uint8_t mask) {
    int s = static_cast<int>(saver);
    do {
      s = (s + 1) % SAVER_COUNT;
    } while (!(mask >> s & 1));
    saver = static_cast<Saver>(s);
    const uint32_t seed = esp_random();
    switch (saver) {
      case Saver::Matrix: matrix.start(seed); break;
      case Saver::Stars: stars.start(seed); break;
      case Saver::Snake: snake.start(seed); break;
      case Saver::Fire: fire.start(seed); break;
      case Saver::Life: life.start(seed); break;
      case Saver::Art: art.start(seed); break;
      default: break;
    }
  }

  void draw(uint32_t dtMs) {
    canvas.clear();
    switch (saver) {
      case Saver::Matrix: matrix.animate(dtMs); matrix.draw(canvas); break;
      case Saver::Stars: stars.animate(dtMs); stars.draw(canvas); break;
      case Saver::Snake: snake.animate(dtMs); snake.draw(canvas); break;
      case Saver::Fire: fire.animate(dtMs); fire.draw(canvas); break;
      case Saver::Life: life.animate(dtMs); life.draw(canvas); break;
      case Saver::Art: art.animate(dtMs); art.draw(canvas); break;
      default: {
        const time_t now = time(nullptr);
        tm t;
        localtime_r(&now, &t);
        drawBigClock(canvas, t.tm_hour, t.tm_min, t.tm_sec % 2 == 0);
      }
    }
  }
};

// ---- Clock, ticker and WiFi hints -------------------------------------------

struct Ticker {
  uint16_t cells[TICKER_TEXT * 2];
  int count = 0;

  void set(const char* utf8) {
    char text[TICKER_TEXT * 2];
    toDisplayText(utf8, text, sizeof(text));
    count = layoutText(text, cells, TICKER_TEXT * 2);
  }
  uint32_t passMs() const { return (count + COLS) * TICKER_STEP_MS; }
  // Run through once from right to left
  void drawPass(int row, uint32_t elapsedMs) const {
    canvas.drawCells(row, cells, count, static_cast<int>(elapsedMs / TICKER_STEP_MS) - COLS);
  }
  // Message: one fast pass between two moving lines
  uint32_t messageMs() const { return (count + COLS) * MESSAGE_STEP_MS; }
  void drawMessage(uint32_t elapsedMs) const {
    const int step = elapsedMs / MESSAGE_STEP_MS;
    canvas.drawCells(2, cells, count, step - COLS);
    for (int c = 0; c < COLS; c++) {
      canvas.cell[c] = (c + step) % 4 < 2 ? SEG_MID_LEFT | SEG_MID_RIGHT : 0;
      canvas.cell[4 * COLS + c] = (c + step) % 4 < 2 ? 0 : SEG_MID_LEFT | SEG_MID_RIGHT;
    }
  }
  void drawIdle(int row, uint32_t elapsedMs) const {
    if (count <= COLS) {
      canvas.drawCells(row, cells, count, -((COLS - count) / 2));
    } else {
      drawPass(row, elapsedMs % passMs());
    }
  }
} ticker, message;

bool timeValid() { return time(nullptr) > 1700000000; }

bool isNight(const Settings& s) {
  if (s.night == Night::Off || !timeValid()) return false;
  const time_t now = time(nullptr);
  tm t;
  localtime_r(&now, &t);
  return inPeriod(t.tm_hour * 60 + t.tm_min, s.nightFrom, s.nightTo);
}

void drawClock(uint32_t elapsedMs) {
  static const char* const DAYS[][2] = {{"SUN", "SO"}, {"MON", "MO"}, {"TUE", "DI"}, {"WED", "MI"},
                                        {"THU", "DO"}, {"FRI", "FR"}, {"SAT", "SA"}};
  const time_t now = time(nullptr);
  tm t;
  localtime_r(&now, &t);
  char text[32];
  canvas.clear();
  snprintf(text, sizeof(text), "%02d.%02d.%02d", t.tm_hour, t.tm_min, t.tm_sec);
  canvas.drawCentered(1, text);
  const char* day = DAYS[t.tm_wday % 7][german];
  if (german) {
    snprintf(text, sizeof(text), "%s %02d.%02d.%04d", day, t.tm_mday, t.tm_mon + 1, t.tm_year + 1900);
  } else {
    snprintf(text, sizeof(text), "%s %04d-%02d-%02d", day, t.tm_year + 1900, t.tm_mon + 1, t.tm_mday);
  }
  canvas.drawCentered(2, text);
  ticker.drawIdle(4, elapsedMs);
}

void drawSetup() {
  char line[24];
  canvas.clear();
  canvas.drawCentered(0, tr("WIFI SETUP", "WLAN EINRICHTEN"));
  toDisplayText(SETUP_SSID, line, sizeof(line));
  canvas.drawCentered(1, line);
  snprintf(line, sizeof(line), tr("KEY %s", "CODE %s"), net::setupKey());
  canvas.drawCentered(2, line);
  canvas.drawCentered(4, "192.168.4.1");
}

void drawAddress() {
  const uint32_t ip = net::ip;
  char line[24];
  snprintf(line, sizeof(line), "%u.%u.%u.%u", static_cast<unsigned>(ip & 255),
           static_cast<unsigned>(ip >> 8 & 255), static_cast<unsigned>(ip >> 16 & 255),
           static_cast<unsigned>(ip >> 24));
  canvas.clear();
  canvas.drawCentered(1, tr("WIFI CONNECTED", "WLAN VERBUNDEN"));
  canvas.drawCentered(3, line);
}

void drawJoin(Join join) {
  canvas.clear();
  if (join == Join::Trying) {
    canvas.drawCentered(1, tr("CONNECTING", "VERBINDE"));
    canvas.drawCentered(2, tr("TO YOUR WIFI", "MIT DEM WLAN"));
    canvas.drawCentered(3, tr("PLEASE WAIT", "BITTE WARTEN"));
    return;
  }
  canvas.drawCentered(0, tr("WIFI FAILED", "WLAN-FEHLER"));
  canvas.drawCentered(1, "------------");
  switch (join) {
    case Join::NotFound:
      canvas.drawCentered(2, tr("NETWORK", "NETZWERK"));
      canvas.drawCentered(3, tr("NOT FOUND", "NICHT GEFUNDEN"));
      break;
    case Join::Password:
      canvas.drawCentered(2, tr("CHECK THE", "PASSWORT"));
      canvas.drawCentered(3, tr("PASSWORD", "BITTE PRUEFEN"));
      break;
    default:
      canvas.drawCentered(2, tr("NO CONNECTION", "KEINE VERBINDUNG"));
      canvas.drawCentered(3, tr("TO THE ROUTER", "ZUM ROUTER"));
      break;
  }
}

// ---- Main loop --------------------------------------------------------------

enum class Scene { None, Waiting, Lost, Connected, Track, Title, Visual, Clock, Setup, Join, Address, Ticker, Volume, Saver,
                   Message, Alarm, Update, Weather, News };

// These take turns without music.
enum class Slot { Clock, Weather, News, Saver, Count };

void showBoot() {
  const uint32_t start = millis();
  for (uint32_t t = 0; t < BOOT_MS; t = millis() - start) {
    drawBoot(canvas, t);
    display.show(canvas);
    vTaskDelay(pdMS_TO_TICKS(UI_FRAME_MS));
  }
}

void uiTask(void*) {
  display.setBrightness(settingsGet().brightness);
  showBoot();

  Scene scene = Scene::None;
  uint32_t sceneMs = 0;
  Visual visual = Visual::Bars;
  uint32_t visualMs = 0;
  bool wasConnected = false;
  bool wasPlaying = false;
  bool showLost = false;
  uint32_t lostMs = 0;
  bool showTitle = false;
  uint32_t quietMs = millis();  // last change of Bluetooth state or title
  bool showTicker = false;
  uint32_t tickerMs = 0;
  bool showAddress = false;
  uint32_t addressMs = 0;
  bool wasOnline = false;
  Join joinSeen = Join::None;
  Settings settings = {};
  uint32_t settingsSeen = 0;
  SaverStage& stage = *new SaverStage;  // large, so it ends up in PSRAM
  bool idle = false;
  Slot slot = Slot::Clock;
  uint32_t slotMs = 0;
  Weather weather = {};
  News& news = *new News();  // large, too
  int newsFirst = 0;  // first headline of this turn
  uint32_t connectedMs = 0;
  uint32_t volumeSeen = volumeVersion;
  int lastVolume = -1;  // not known yet
  bool showVolume = false;
  uint32_t volumeMs = 0;
  uint8_t brightness = 0;
  uint32_t messageSeen = 0;
  bool showMessage = false;
  uint32_t messageMs = 0;
  AlarmTimer alarmTimer;
  uint32_t alarmMs = 0;      // start of ringing or snoozing
  uint32_t alarmLimit = 0;   // how long that lasts
  uint32_t busyUs = 0;
  uint32_t frames = 0;
  TickType_t wake = xTaskGetTickCount();

  const auto nextVisual = [&] {
    int v = static_cast<int>(visual);
    do {
      v = (v + 1) % VISUAL_COUNT;
    } while (!(settings.visuals >> v & 1));  // at least one is always on
    visual = static_cast<Visual>(v);
    visualMs = millis();
  };

  for (;;) {
    const uint32_t startUs = micros();
    const uint32_t now = millis();
    const bool isConnected = connected;
    const bool isPlaying = isConnected && playing;
    const bool newTrack = trackView.update();

    if (settingsSeen != settingsVersion()) {
      settingsSeen = settingsVersion();
      const uint32_t oldRowMs = settings.newsRowMs;
      settings = settingsGet();
      if (slot == Slot::News && oldRowMs) {
        slotMs = now - newsAtSpeed(now - slotMs, oldRowMs, settings.newsRowMs);  // the text does not jump
      }
      ticker.set(settings.ticker);
      if (!(settings.visuals >> static_cast<int>(visual) & 1)) nextVisual();
    }
    if (isConnected && !wasConnected) connectedMs = now;
    if (isConnected != wasConnected || isPlaying != wasPlaying || newTrack) quietMs = now;

    const bool isOnline = net::mode == NetMode::Online;
    if (isOnline && !wasOnline) {
      showAddress = true;
      addressMs = now;
    }
    if (!isOnline || now - addressMs >= ADDRESS_MS) showAddress = false;
    wasOnline = isOnline;

    if (app::tickerRequest.exchange(false) && ticker.count > 0) {
      showTicker = true;
      tickerMs = now;
    }
    if (now - tickerMs >= ticker.passMs()) showTicker = false;

    if (volumeSeen != volumeVersion) {
      volumeSeen = volumeVersion;
      const int value = volume;
      Serial.printf("Volume: %d, before %d\n", value, lastVolume);
      // The phone repeats the volume on every new track and sends it after connecting
      if (value != lastVolume) {
        showVolume = settings.showVolume && isConnected && now - connectedMs > 3000;
        volumeMs = now;
      }
      lastVolume = value;
    }
    if (now - volumeMs >= VOLUME_MS) showVolume = false;

    if (messageSeen != messageVersion) {
      messageSeen = messageVersion;
      char text[TICKER_TEXT];
      portENTER_CRITICAL(&trackLock);
      memcpy(text, sharedMessage, sizeof(text));
      portEXIT_CRITICAL(&trackLock);
      message.set(text);
      showMessage = message.count > 0;
      messageMs = now;
    }
    if (now - messageMs >= message.messageMs()) showMessage = false;

    tm clock = {};
    if (timeValid()) {
      const time_t seconds = time(nullptr);
      localtime_r(&seconds, &clock);
    }
    using app::AlarmCommand;
    using app::AlarmState;
    AlarmState alarm = app::alarmState;
    const AlarmCommand command = app::alarmCommand.exchange(AlarmCommand::None);
    const bool due = timeValid() && alarmTimer.due((clock.tm_wday + 6) % 7, clock.tm_hour * 60 + clock.tm_min,
                                                   settings.alarm, settings.alarmTime, settings.alarmDays);
    const bool over = alarm != AlarmState::Off && now - alarmMs >= alarmLimit;
    if (due || command == AlarmCommand::Test || (alarm == AlarmState::Snoozing && over)) {
      alarm = AlarmState::Ringing;
      alarmMs = now;
      alarmLimit = isPlaying ? ALARM_MUSIC_MS : ALARM_MS;
    } else if (alarm == AlarmState::Ringing && command == AlarmCommand::Snooze) {
      alarm = AlarmState::Snoozing;
      alarmMs = now;
      alarmLimit = SNOOZE_MS;
    } else if (over || command == AlarmCommand::Stop ||
               (alarm == AlarmState::Ringing && isPlaying && !wasPlaying)) {
      alarm = AlarmState::Off;
    }
    app::alarmState = alarm;
    if (alarm == AlarmState::Ringing && !isPlaying) soundAlarm();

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
    } else if (newTrack && settings.showTitle && !trackView.empty()) {
      showTitle = true;
    } else if (showTitle && now - trackView.startMs >= trackView.readMs()) {
      showTitle = false;
      nextVisual();  // every track gets a different visual
    } else if (!showTitle && now - visualMs >= settings.changeSeconds * 1000u) {
      nextVisual();
    }
    if (app::nextVisual.exchange(false)) {
      showTitle = false;
      nextVisual();
    }

    const bool saverRequest = app::nextSaver.exchange(false) && !isPlaying && settings.savers;
    const bool haveWeather = settings.showWeather && settings.place[0] && weatherGet(weather);
    const bool weatherRequest = app::weatherRequest.exchange(false) && !isPlaying && haveWeather;
    const bool haveNews = settings.showNews && newsCount();
    const bool newsRequest = app::newsRequest.exchange(false) && !isPlaying && haveNews;
    const bool slotRequest = saverRequest || weatherRequest || newsRequest;
    if (slotRequest) quietMs = now - IDLE_AFTER_MS;

    const Join join = net::join;
    Scene next;
    if (showTicker) {
      next = Scene::Ticker;
    } else if (isPlaying) {
      next = showTitle ? Scene::Title : Scene::Visual;
    } else if (isConnected) {
      next = trackView.empty() ? Scene::Connected : Scene::Track;
    } else {
      next = showLost ? Scene::Lost : Scene::Waiting;
    }
    const uint32_t quiet = now - quietMs;
    const bool wasIdle = idle;
    idle = false;
    if (!isPlaying && !showTicker && !showMessage) {
      if (showAddress) {
        next = Scene::Address;
      } else if (join != Join::None) {
        next = Scene::Join;
      } else if (quiet >= IDLE_AFTER_MS) {
        idle = true;
        const bool clockOn = settings.showClock && timeValid();
        uint8_t savers = settings.savers;
        if (!timeValid()) savers &= ~(1u << static_cast<int>(Saver::Clock));
        constexpr int SLOTS = static_cast<int>(Slot::Count);
        const bool available[SLOTS] = {clockOn, haveWeather, haveNews, savers != 0};
        const uint32_t duration[SLOTS] = {CLOCK_MS, weatherPages(weather) * WEATHER_PAGE_MS,
                                          slot == Slot::News ? newsMs(news, newsFirst, settings.newsRowMs) : 0, SAVER_MS};
        if (!wasIdle) {
          slot = Slot::Clock;
          slotMs = now;
        }
        int current = static_cast<int>(slot);
        const bool saverGone = slot == Slot::Saver && !(savers >> static_cast<int>(stage.saver) & 1);
        bool begin = slotRequest;
        if (begin) {
          current = static_cast<int>(saverRequest ? Slot::Saver : weatherRequest ? Slot::Weather : Slot::News);
        } else if (!available[current] || saverGone || now - slotMs >= duration[current]) {
          for (int i = 0; i < SLOTS && !begin; i++) {  // the last try is the same slot again
            current = (current + 1) % SLOTS;
            begin = available[current];
          }
        }
        if (begin) {
          slot = static_cast<Slot>(current);
          slotMs = now;
          if (slot == Slot::Saver) stage.next(savers);
          if (slot == Slot::News) {
            newsFirst += NEWS_ROUND;  // go on where the last turn ended
            newsGet(news);
            if (newsFirst >= news.count) newsFirst = 0;
          }
        }
        if (available[current]) {
          static constexpr Scene SCENES[SLOTS] = {Scene::Clock, Scene::Weather, Scene::News, Scene::Saver};
          next = SCENES[current];
        }
        // Without WiFi, the setup hint takes turns with everything else
        if (!slotRequest && net::mode == NetMode::Setup && quiet / SETUP_ALTERNATE_MS % 4 == 1) {
          next = Scene::Setup;
        }
      }
    }
    if (join != joinSeen) {
      joinSeen = join;
      if (next == Scene::Join) scene = Scene::None;  // animate every new message
    }
    if (showMessage) next = Scene::Message;
    if (showVolume) next = Scene::Volume;
    if (alarm == AlarmState::Ringing) next = Scene::Alarm;
    const int updatePercent = net::updatePercent;
    if (updatePercent >= 0) next = Scene::Update;

    const bool night = isNight(settings) && next != Scene::Alarm;
    const bool dark = settings.night == Night::Dark && idle && night &&
                      next != Scene::Volume && next != Scene::Update;
    uint8_t level = night ? min(settings.nightBrightness, settings.brightness) : settings.brightness;
    if (next == Scene::Update) level = min(level, UPDATE_BRIGHTNESS);
    if (level != brightness) {
      brightness = level;
      display.setBrightness(level);
    }

    const bool showsTrack = next == Scene::Track || next == Scene::Title;
    if (next != scene || (newTrack && showsTrack)) {
      // Coming back from the volume overlay needs no transition
      sceneMs = scene == Scene::Volume || scene == Scene::Message ? now - FLAP_MS : now;
      scene = next;
    }

    switch (scene) {
      case Scene::Visual: drawVisual(visual, UI_FRAME_MS); break;
      case Scene::Title:
      case Scene::Track: trackView.draw(); break;
      case Scene::Connected: drawScreen(SCREEN_CONNECTED); break;
      case Scene::Lost: drawScreen(SCREEN_LOST); break;
      case Scene::Clock: drawClock(now - sceneMs); break;
      case Scene::Setup: drawSetup(); break;
      case Scene::Join: drawJoin(join); break;
      case Scene::Address: drawAddress(); break;
      case Scene::Volume: drawVolume(canvas, (volume * 100 + 63) / 127); break;
      case Scene::Message:
        canvas.clear();
        message.drawMessage(now - messageMs);
        break;
      case Scene::Alarm:
        canvas.clear();
        drawAlarm(canvas, now - alarmMs, clock.tm_hour, clock.tm_min);
        break;
      case Scene::Update: drawUpdate(canvas, updatePercent); break;
      case Scene::Weather: drawWeather(canvas, weather, settings.place, now - slotMs); break;
      case Scene::News: drawNews(canvas, news, newsFirst, now - slotMs, settings.newsRowMs); break;
      case Scene::Saver: stage.draw(UI_FRAME_MS); break;
      case Scene::Ticker:
        canvas.clear();
        ticker.drawPass(2, now - tickerMs);
        break;
      default: drawScreen(SCREEN_WAITING); break;
    }
    const bool animated = scene == Scene::Visual || scene == Scene::Ticker ||
                          scene == Scene::Volume || scene == Scene::Saver ||
                          scene == Scene::Message || scene == Scene::Alarm || scene == Scene::Update ||
                          scene == Scene::Weather || scene == Scene::News;  // have their own transitions
    if (dark) {
      canvas.clear();
    } else if (settings.flap && (scene == Scene::Title || scene == Scene::Track)) {
      splitFlap(canvas, now - sceneMs);
    } else if (!animated) {
      decrypt(canvas, now - sceneMs, DECRYPT_MS, sceneMs);
    }
    uint32_t position, duration;
    if (!dark && showsTrack && app::getProgress(position, duration)) {
      drawProgress(canvas, position, duration);
    }

    busyUs += micros() - startUs;
    display.show(canvas);

    if (++frames == 500) {
      Serial.printf("UI: %lu us per frame, free heap: %lu, free stack: %u\n",
                    static_cast<unsigned long>(busyUs / frames),
                    static_cast<unsigned long>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
                    static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));
      frames = busyUs = 0;
    }
    vTaskDelayUntil(&wake, pdMS_TO_TICKS(UI_FRAME_MS));
  }
}

}  // namespace

void setup() {
  Serial.begin(115200);
  heap_caps_malloc_extmem_enable(256);  // larger blocks preferably go to PSRAM
  if (!psramFound()) Serial.println("PSRAM missing, WiFi will not start");
  ring = static_cast<int16_t*>(allocLarge(RING_SIZE * sizeof(int16_t)));
  if (psramFound()) {
    cover.begin(static_cast<uint8_t*>(allocLarge(app::COVER_BYTES)),
                static_cast<uint8_t*>(allocLarge(app::COVER_BYTES)), app::COVER_BYTES, esp_random());
  }
  settingsBegin();
  // setup() runs on core 1, so the display interrupt ends up there too.
  if (!display.begin()) Serial.println("Display: failed to start");
  xTaskCreatePinnedToCore(uiTask, "ui", 6144, nullptr, 2, nullptr, 1);

  auto config = i2s.defaultConfig(TX_MODE);
  config.sample_rate = 44100;  // adjusted by the Bluetooth stack
  config.channels = 2;
  config.bits_per_sample = 16;
  config.i2s_format = I2S_STD_FORMAT;  // MAX98357A (the "B" would be left-justified)
  config.pin_bck = PIN_I2S_AMP_BCK;
  config.pin_ws = PIN_I2S_AMP_WS;
  config.pin_data = PIN_I2S_AMP_DATA;
  config.buffer_count = AUDIO_BUFFERS;
  config.buffer_size = AUDIO_BUFFER_FRAMES;
  i2s.begin(config);
  a2dp.set_output(i2s);

  // Before the volume control so that the spectrum does not depend on it
  a2dp.set_raw_stream_reader(onAudio);
  a2dp.set_on_connection_state_changed(onConnection);
  a2dp.set_on_audio_state_changed(onAudioState);
  a2dp.set_avrc_metadata_callback(onMetadata);
  a2dp.set_avrc_metadata_attribute_mask(ESP_AVRC_MD_ATTR_TITLE | ESP_AVRC_MD_ATTR_ARTIST |
                                        ESP_AVRC_MD_ATTR_ALBUM | ESP_AVRC_MD_ATTR_PLAYING_TIME);
  a2dp.set_avrc_rn_playstatus_callback(onPlayStatus);
  a2dp.set_avrc_rn_play_pos_callback(onPosition, 5);
  a2dp.set_on_volumechange(onVolume);
  a2dp.set_auto_reconnect(false);
  a2dp.start(BT_DEVICE_NAME);
  net::begin();
}

void loop() {
  net::loop();
  weatherLoop();
  newsLoop();
  static int led = -1;
  static uint32_t seen = 0;
  if (seen != settingsVersion()) {
    seen = settingsVersion();
    const int wanted = settingsGet().led;
    if (wanted != led) setBoardLed(led = wanted);
  }
  coverLoop();
  settingsLoop();
  delay(5);
}
