#include "AlphaDisplay.h"

#include <Arduino.h>
#include <SPI.h>
#include <driver/gpio.h>
#include <rom/ets_sys.h>
#include <soc/gpio_struct.h>
#include <soc/spi_struct.h>

#include "config.h"

namespace {

constexpr uint32_t OE_MASK = 1u << PIN_DISP_OE;
constexpr uint32_t STROBE_MASK = 1u << PIN_DISP_STROBE;
constexpr int SHIFT_BITS = 240;
constexpr uint32_t SHIFT_US = SHIFT_BITS * 1000000ull / DISP_SPI_HZ + 10;
constexpr uint32_t DARK_US = DISP_SETTLE_US + SHIFT_US + DISP_GAP_US;
constexpr uint32_t MAX_LIT_US = DISP_SLOT_US - DARK_US;
constexpr uint32_t MIN_LIT_US = 5;  // A6276: OE-Puls mindestens 4,5 us

static_assert(PIN_DISP_OE < 32 && PIN_DISP_STROBE < 32, "GPIO.out_w1ts deckt nur GPIO 0-31 ab");
static_assert(DISP_SPI_HZ <= 10000000, "A6276: max. 10 MHz in Kaskade");
static_assert(DISP_SLOT_US > 2 * DARK_US, "Anzeige waere ueberwiegend dunkel");

SPIClass spi(VSPI);

uint8_t reverseBits(uint8_t v) {
  v = (v >> 4) | (v << 4);
  v = ((v & 0xCC) >> 2) | ((v & 0x33) << 2);
  return ((v & 0xAA) >> 1) | ((v & 0x55) << 1);
}

}  // namespace

bool AlphaDisplay::begin() {
  // Zuerst dunkel schalten: In den Registern steht nach dem Einschalten Zufall.
  gpio_set_level(static_cast<gpio_num_t>(PIN_DISP_OE), 1);
  pinMode(PIN_DISP_OE, OUTPUT);
  digitalWrite(PIN_DISP_OE, HIGH);
  pinMode(PIN_DISP_STROBE, OUTPUT);
  digitalWrite(PIN_DISP_STROBE, LOW);

  if (!spi.begin(PIN_DISP_CLK, -1, PIN_DISP_DATA, -1)) return false;
  // Bleibt dauerhaft belegt, der Interrupt schreibt direkt in die Register.
  spi.beginTransaction(SPISettings(DISP_SPI_HZ, MSBFIRST, SPI_MODE0));
  SPI3.mosi_dlen.usr_mosi_dbitlen = SHIFT_BITS - 1;
  SPI3.miso_dlen.usr_miso_dbitlen = 0;

  // Stellenauswahl auch in leere Bilder eintragen
  show(Canvas{});
  front_ = 1;
  swapPending_ = false;
  show(Canvas{});
  swapPending_ = false;
  setBrightness(DISP_BRIGHTNESS);

  gptimer_config_t config = {};
  config.clk_src = GPTIMER_CLK_SRC_DEFAULT;
  config.direction = GPTIMER_COUNT_UP;
  config.resolution_hz = 1000000;
  if (gptimer_new_timer(&config, &timer_) != ESP_OK) return false;

  gptimer_event_callbacks_t callbacks = {};
  callbacks.on_alarm = onAlarm;
  gptimer_alarm_config_t alarm = {};
  alarm.alarm_count = DISP_SLOT_US;
  return gptimer_register_event_callbacks(timer_, &callbacks, this) == ESP_OK &&
         gptimer_set_alarm_action(timer_, &alarm) == ESP_OK &&
         gptimer_enable(timer_) == ESP_OK && gptimer_start(timer_) == ESP_OK;
}

void AlphaDisplay::setBrightness(uint8_t value) {
  const uint32_t us = MAX_LIT_US * value / 255;
  litUs_ = us < MIN_LIT_US ? 0 : us;
}

void AlphaDisplay::show(const Canvas& canvas) {
  // Letztes Bild noch nicht uebernommen: hoechstens ein Durchlauf (8 ms).
  while (swapPending_) vTaskDelay(1);

  auto& back = shift_[front_ ^ 1];
  for (int d = 0; d < DIGITS; d++) {
    uint8_t* out = reinterpret_cast<uint8_t*>(back[d]);
    for (int m = 0; m < MODULES; m++) {
      const uint16_t segments = canvas.cell[m * DIGITS + d];
      // Segmente mit Bit 0 zuerst, Stellenauswahl mit Bit 7 zuerst
      *out++ = reverseBits(segments & 0xFF);
      *out++ = reverseBits(segments >> 8);
      *out++ = 1u << d;
    }
  }
  __sync_synchronize();
  swapPending_ = true;
}

// Laedt die 240 Bit der aktuellen Stelle in den SPI-Puffer und kehrt sofort
// zurueck. Geschoben wird im Hintergrund.
void IRAM_ATTR AlphaDisplay::startShift() {
  const uint32_t* src = shift_[front_][digit_];
  for (int i = 0; i < WORDS; i++) SPI3.data_buf[i] = src[i];
  SPI3.cmd.usr = 1;
}

// Fuehrt die faellige Phase aus und liefert die Zeit bis zur naechsten in us.
//
// Geschoben wird nur bei dunkler Anzeige. Leuchtet sie dabei, stoeren die
// LED-Stroeme die Kette: Ab dem dritten Modul kommen dann nur noch Einsen an.
uint32_t IRAM_ATTR AlphaDisplay::step() {
  switch (phase_) {
    case Phase::Dark:
      GPIO.out_w1ts = OE_MASK;
      phase_ = Phase::Shift;
      return DISP_SETTLE_US + MAX_LIT_US - litNowUs_;

    case Phase::Shift:
      if (++digit_ == DIGITS) {
        digit_ = 0;
        if (swapPending_) {
          front_ = front_ ^ 1;
          swapPending_ = false;
        }
      }
      startShift();
      phase_ = Phase::Latch;
      return SHIFT_US;

    case Phase::Latch:
      if (SPI3.cmd.usr) return 20;  // noch nicht fertig geschoben
      GPIO.out_w1ts = STROBE_MASK;
      ets_delay_us(1);  // Latch-Puls >= 100 ns
      GPIO.out_w1tc = STROBE_MASK;
      phase_ = Phase::Light;
      return DISP_GAP_US;

    case Phase::Light:
    default:
      litNowUs_ = litUs_;
      phase_ = Phase::Dark;
      if (litNowUs_ == 0) return MIN_LIT_US;  // Helligkeit 0: dunkel lassen
      GPIO.out_w1tc = OE_MASK;
      return litNowUs_;
  }
}

bool IRAM_ATTR AlphaDisplay::onAlarm(gptimer_handle_t timer,
                                     const gptimer_alarm_event_data_t* event, void* self) {
  gptimer_alarm_config_t alarm = {};
  alarm.alarm_count = event->count_value + static_cast<AlphaDisplay*>(self)->step();
  gptimer_set_alarm_action(timer, &alarm);
  return false;
}
