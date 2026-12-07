#include "m5_board.h"

#include <M5Unified.h>
#include <cstring>
#include <ctime>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <sys/time.h>

static const char *TAG = "m5_board";
static bool s_board_ready = false;

// CoreS3 の M5.Touch は GPIO21(AW9523 INT) ゲート付きで空になり得るため、
// タッチパネル制御 IC（FT6336）を In_I2C で直接読む。
// I2C アドレス = バス上の「どのチップか」。レジスタアドレス = そのチップ内の「どの項目か」。
static constexpr uint8_t kFt6336Addr = 0x38;   // FT6336 の I2C スレーブアドレス
static constexpr uint32_t kFt6336Freq = 400000; // I2C ビットレート (Hz)。400 kHz Fast-mode
static constexpr uint8_t kAw9523Addr = 0x58;   // AW9523（GPIO 拡張）の I2C スレーブアドレス
static constexpr int kFt6336ReadRetry = 5;     // 連続一致を待つ最大読み出し回数（Touch_FT5x06 相当）

static bool s_touch_pressed = false;
static bool s_touch_was_pressed = false;
static bool s_touch_was_released = false;
static int s_touch_x = -1;
static int s_touch_y = -1;

static void log_memory(const char *when)
{
  ESP_LOGI(TAG, "%s: internal free=%u largest=%u, dma largest=%u, psram free=%u, stack hwm=%u",
           when,
           (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
           (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL),
           (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_DMA),
           (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
           (unsigned)uxTaskGetStackHighWaterMark(NULL));
}

static void init_ft6336(void)
{
  // Touch_FT5x06::_check_init 相当（INT ゲートを通さず）。
  M5.In_I2C.writeRegister8(kFt6336Addr, 0x00, 0x00, kFt6336Freq);
  uint8_t id[6] = {};
  const bool id_ok = M5.In_I2C.readRegister(kFt6336Addr, 0xA3, id, sizeof(id), kFt6336Freq);
  M5.In_I2C.writeRegister8(kFt6336Addr, 0xA4, 0x00, kFt6336Freq); // INT polling
  M5.In_I2C.writeRegister8(kFt6336Addr, 0xA5, 0x00, kFt6336Freq); // Active
  ESP_LOGI(TAG, "FT6336 init: id_ok=%d CIPHER=0x%02x FIRM=0x%02x VEND=0x%02x",
           (int)id_ok, id[0], id[3], id[5]);
}

// TD_STATUS(0x02) + point0(0x03..0x06) を読み、連続 2 回一致したフレームだけ採用する。
// I2C 失敗、または kFt6336ReadRetry 回以内に一致しなければ false。
static bool read_ft6336_stable(uint8_t out[5])
{
  uint8_t buf[2][5] = {};
  for (int i = 0; i < kFt6336ReadRetry; ++i) {
    uint8_t *cur = buf[i & 1];
    if (!M5.In_I2C.readRegister(kFt6336Addr, 0x02, cur, 5, kFt6336Freq)) {
      return false;
    }
    if (i > 0 && memcmp(buf[0], buf[1], 5) == 0) {
      memcpy(out, cur, 5);
      return true;
    }
  }
  return false;
}

static void poll_touch(void)
{
  // 1 フレーム分のエッジは毎回リセット。無効サンプル時はここで終わり、前回状態を残す。
  s_touch_was_pressed = false;
  s_touch_was_released = false;

  // TD_STATUS(0x02) + point0(0x03..0x06)。Touch_FT5x06 と同じ配置。
  uint8_t raw[5] = {};
  const bool ok = read_ft6336_stable(raw);

  // AW9523 INT latch を掃除（他周辺向け）
  uint8_t aw[2];
  M5.In_I2C.readRegister(kAw9523Addr, 0x00, aw, sizeof(aw), kFt6336Freq);

  // I2C 失敗・フレーム不安定は「離した」ではない。偽の release/press を出さない。
  if (!ok) {
    return;
  }

  const bool pressed = (raw[0] & 0x0Fu) != 0;
  if (pressed) {
    m5gfx::touch_point_t tp = {};
    // FT6336 は XY を 12bit で持ち、各軸 2 バイトに分割している。
    //   raw[1]: [event:4][X11-8:4]  → & 0x0F で X の上位 4bit だけ残す
    //   raw[2]: [X7-0:8]
    //   raw[3]: [id:4][Y11-8:4]     → & 0x0F で Y の上位 4bit だけ残す
    //   raw[4]: [Y7-0:8]
    // & しないと event/id が座標に混ざる。<< 8 で上位側へずらして下位バイトと | する。
    tp.x = (int16_t)(((raw[1] & 0x0F) << 8) | raw[2]);
    tp.y = (int16_t)(((raw[3] & 0x0F) << 8) | raw[4]);
    M5.Display.convertRawXY(&tp, 1);
    s_touch_x = tp.x;
    s_touch_y = tp.y;
  }

  s_touch_was_pressed = pressed && !s_touch_pressed;
  s_touch_was_released = !pressed && s_touch_pressed;
  s_touch_pressed = pressed;

  if (s_touch_was_pressed || s_touch_was_released) {
    ESP_LOGI(TAG, "touch %s xy=%d,%d",
             s_touch_was_pressed ? "down" : "up", s_touch_x, s_touch_y);
  }
}

static constexpr int kDaysInCommonYear = 365;
static constexpr int kLeapYearInterval = 4;
static constexpr int kCenturyYearInterval = 100;
static constexpr int kYearsPerGregorianEra = 400;
static constexpr int kLeapYearRestoredAtEraBoundary = 1;
// 例: 400 年周期では 4 年ごとの候補が 100 回。100/200/300/400 年を除き、400 年目を戻すので 100 - 4 + 1 = 97 回。
static constexpr int kLeapDaysPerGregorianEra =
    kYearsPerGregorianEra / kLeapYearInterval
    - kYearsPerGregorianEra / kCenturyYearInterval + kLeapYearRestoredAtEraBoundary;
// 400 * 365 + 97 = 146097 日。
static constexpr int kDaysPerGregorianEra =
    kYearsPerGregorianEra * kDaysInCommonYear + kLeapDaysPerGregorianEra;

static constexpr int kMonthsInYear = 12;
static constexpr int kMonthsBeforeMarch = 2;
static constexpr int kMarchMonthNumber = kMonthsBeforeMarch + 1;
static constexpr int kMonthsInMarchToJulyBlock = 5;
static constexpr int kDaysInMarchToJulyBlock = 153; // 3 月から 7 月までの日数: 31 + 30 + 31 + 30 + 31
// 整数除算の補正値。3 月基準の月開始オフセット（4 月=31 日、7 月=122 日）を得る。
static constexpr int kMonthStartOffsetBias = 2;
static constexpr int kFirstDayOfMonthNumber = 1;
// 0000-03-01 から Unix epoch（1970-01-01）までの日数。
static constexpr int64_t kDaysFromCivilEpochToUnixEpoch = 719468;

// proleptic Gregorian の日付を、TZ や mktime に依存せず 1970-01-01 からの日数に変換する。

// 計算例（UTC 2026-12-04 13:44:27 = JST 22:44:27）:
// era=2026/400=5, year_of_era=2026-5*400=26
// 12月は3月基準で month=12-3=9、days_before_month=(153*9+2)/5=275
// day_of_year=275+4-1=278, leap_days_before_year=26/4-26/100=6
// day_of_era=26*365+6+278=9774
// 経過日数=5*146097+9774-719468=20791（日）
// この関数は日数を返し、呼び出し側が時刻を加算する:
// 20791*86400+13*3600+44*60+27=1796391867（Unix秒）
static int64_t days_from_civil(int year, int month, int day)
{
  const bool january_or_february = month <= kMonthsBeforeMarch;
  if (january_or_february) {
    --year;
  }

  // この関数は1970年より前の日付を除外した後にだけ呼ばれる。
  const int era = year / kYearsPerGregorianEra;
  const int year_of_era = year - era * kYearsPerGregorianEra;
  const int march_based_month = january_or_february
      ? month + kMonthsInYear - kMarchMonthNumber
      : month - kMarchMonthNumber;
  const int days_before_month =
      (kDaysInMarchToJulyBlock * march_based_month + kMonthStartOffsetBias)
      / kMonthsInMarchToJulyBlock;
  const int day_of_year = days_before_month + day - kFirstDayOfMonthNumber;
  const int leap_days_before_year =
      year_of_era / kLeapYearInterval - year_of_era / kCenturyYearInterval;
  const int day_of_era =
      year_of_era * kDaysInCommonYear + leap_days_before_year + day_of_year;

  return static_cast<int64_t>(era) * kDaysPerGregorianEra
       + day_of_era - kDaysFromCivilEpochToUnixEpoch;
}

static bool read_rtc_unixtime(int64_t *out)
{
  if (!M5.Rtc.isEnabled()) {
    return false;
  }
  // BM8563 の VL ビット。電源が落ちて時刻が保証されないことを示す。時刻の書き込みでクリアされる
  if (M5.Rtc.getVoltLow()) {
    return false;
  }
  m5::rtc_datetime_t dt;
  if (!M5.Rtc.getDateTime(&dt) || !dt.time.isValid()) {
    return false;
  }
  const auto &d = dt.date;
  if (d.year < 1970 || d.month < 1 || d.month > 12 || d.date < 1 || d.date > 31) {
    return false;
  }
  *out = days_from_civil(d.year, d.month, d.date) * 86400
       + dt.time.hours * 3600 + dt.time.minutes * 60 + dt.time.seconds;
  return true;
}

static void set_system_time(int64_t unixtime)
{
  timeval tv = {};
  tv.tv_sec = (time_t)unixtime;
  settimeofday(&tv, nullptr);
}

extern "C" void m5_board_init(void)
{
  log_memory("before M5.begin");

  auto cfg = M5.config();
  M5.begin(cfg);
  s_board_ready = true;

  log_memory("after M5.begin");
  ESP_LOGI(TAG, "board=%d, display=%dx%d, touch=%d",
           (int)M5.getBoard(),
           (int)M5.Display.width(),
           (int)M5.Display.height(),
           (int)M5.Touch.isEnabled());

  init_ft6336();

  int64_t rtc_unixtime = 0;
  const bool rtc_valid = read_rtc_unixtime(&rtc_unixtime);
  if (rtc_valid) {
    set_system_time(rtc_unixtime);
  }
  ESP_LOGI(TAG, "rtc=%d valid=%d unixtime=%lld",
           (int)M5.Rtc.isEnabled(), (int)rtc_valid, (long long)rtc_unixtime);
  ESP_LOGI(TAG, "pmic=%d battery=%d level=%d voltage=%dmV charging=%d",
           (int)M5.Power.getType(),
           (int)M5.Power.getBatteryPresence(),
           m5_board_power_battery_level(),
           m5_board_power_battery_voltage(),
           (int)m5_board_power_charging());

  M5.Display.setTextSize(2);
  M5.Display.setCursor(0, 0);
  M5.Display.println("quick-quotes-quill");
  M5.Display.println("R2P2 starting...");

  log_memory("after draw");
}

extern "C" void m5_board_update(void)
{
  if (!s_board_ready) {
    return;
  }
  // FT6336 直読み。M5.update() はボタン等の更新。
  poll_touch();
  M5.update();
}

extern "C" bool m5_board_display_ready(void)
{
  return s_board_ready;
}

extern "C" int m5_board_display_width(void)
{
  return s_board_ready ? (int)M5.Display.width() : 0;
}

extern "C" int m5_board_display_height(void)
{
  return s_board_ready ? (int)M5.Display.height() : 0;
}

extern "C" void m5_board_display_clear(uint16_t color)
{
  if (!s_board_ready) {
    return;
  }
  M5.Display.fillScreen(color);
}

extern "C" void m5_board_display_set_text_color(uint16_t fg, int32_t bg)
{
  if (!s_board_ready) {
    return;
  }
  if (bg == M5_BOARD_DISPLAY_BG_NONE) {
    M5.Display.setTextColor(fg);
  } else {
    M5.Display.setTextColor(fg, (uint16_t)bg);
  }
}

extern "C" void m5_board_display_set_text_size(uint8_t size)
{
  if (!s_board_ready) {
    return;
  }
  M5.Display.setTextSize(size);
}

extern "C" void m5_board_display_set_cursor(int16_t x, int16_t y)
{
  if (!s_board_ready) {
    return;
  }
  M5.Display.setCursor(x, y);
}

extern "C" void m5_board_display_print(const char *text)
{
  if (!s_board_ready || text == nullptr) {
    return;
  }
  M5.Display.print(text);
}

extern "C" bool m5_board_touch_ready(void)
{
  return s_board_ready && M5.Touch.isEnabled();
}

extern "C" bool m5_board_touch_pressed(void)
{
  return s_board_ready && s_touch_pressed;
}

extern "C" bool m5_board_touch_was_pressed(void)
{
  return s_board_ready && s_touch_was_pressed;
}

extern "C" bool m5_board_touch_was_released(void)
{
  return s_board_ready && s_touch_was_released;
}

extern "C" int m5_board_touch_x(void)
{
  return s_board_ready ? s_touch_x : 0;
}

extern "C" int m5_board_touch_y(void)
{
  return s_board_ready ? s_touch_y : 0;
}

extern "C" bool m5_board_power_ready(void)
{
  return s_board_ready && M5.Power.getType() != m5::Power_Class::pmic_unknown;
}

extern "C" bool m5_board_power_battery_present(void)
{
  return s_board_ready && M5.Power.getBatteryPresence() == m5::battery_presence_t::present;
}

extern "C" int m5_board_power_battery_level(void)
{
  if (!m5_board_power_battery_present()) {
    return -1;
  }
  uint8_t level;
  if (!M5.Power.Axp2101.readRegister(0xA4, &level, 1) || level > 100) {
    return -1;
  }
  return (int)level;
}

extern "C" int m5_board_power_battery_voltage(void)
{
  if (!m5_board_power_battery_present()) {
    return -1;
  }
  const int16_t mv = M5.Power.getBatteryVoltage();
  return mv <= 0 ? -1 : (int)mv;
}

extern "C" bool m5_board_power_charging(void)
{
  return s_board_ready && M5.Power.isCharging();
}

extern "C" bool m5_board_speaker_tone(int64_t frequency_hz, int64_t duration_ms)
{
  // Match M5Unified 0.3.1's default tone waveform and sample-rate scaling.
  constexpr int64_t tone_waveform_samples = 16;
  constexpr int64_t sample_rate_scale = 256;
  constexpr int64_t max_frequency_hz = INT32_MAX / (tone_waveform_samples * sample_rate_scale);
  if (!s_board_ready
      || frequency_hz <= 0
      || frequency_hz > max_frequency_hz
      || duration_ms <= 0
      || duration_ms > INT32_MAX) {
    return false;
  }

  const uint64_t tone_cycles_numerator =
      static_cast<uint64_t>(frequency_hz) * static_cast<uint64_t>(duration_ms);
  // M5Unified treats zero cycles as infinite and converts the float count to uint32_t.
  const float tone_cycles = static_cast<float>(duration_ms) * static_cast<float>(frequency_hz) / 1000.0f;
  if (tone_cycles_numerator < 1000 || tone_cycles >= 4294967296.0f) {
    return false;
  }

  return M5.Speaker.tone(static_cast<float>(frequency_hz),
                         static_cast<uint32_t>(duration_ms));
}

extern "C" bool m5_board_rtc_ready(void)
{
  return s_board_ready && M5.Rtc.isEnabled();
}

extern "C" bool m5_board_rtc_get_unixtime(int64_t *out)
{
  if (!s_board_ready || out == nullptr) {
    return false;
  }
  return read_rtc_unixtime(out);
}

extern "C" bool m5_board_rtc_set_unixtime(int64_t unixtime)
{
  if (!s_board_ready || !M5.Rtc.isEnabled() || unixtime < 0) {
    return false;
  }
  const time_t t = (time_t)unixtime;
  tm utc = {};
  if (gmtime_r(&t, &utc) == nullptr) {
    return false;
  }
  // 年の範囲外（BM8563 は 2099 年まで）や I2C 失敗は M5Unified 側で false
  if (!M5.Rtc.setDateTime(&utc)) {
    return false;
  }
  set_system_time(unixtime);
  return true;
}
