#include "m5_board.h"

#include <M5Unified.h>
#include <cstring>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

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
