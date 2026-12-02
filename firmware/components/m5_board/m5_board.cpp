#include "m5_board.h"

#include <M5Unified.h>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

static const char *TAG = "m5_board";
static bool s_display_ready = false;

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

extern "C" void m5_board_init(void)
{
  log_memory("before M5.begin");

  auto cfg = M5.config();
  M5.begin(cfg);
  s_display_ready = true;

  log_memory("after M5.begin");
  ESP_LOGI(TAG, "board=%d, display=%dx%d", (int)M5.getBoard(), (int)M5.Display.width(), (int)M5.Display.height());

  M5.Display.setTextSize(2);
  M5.Display.setCursor(0, 0);
  M5.Display.println("quick-quotes-quill");
  M5.Display.println("R2P2 starting...");

  log_memory("after draw");
}

extern "C" bool m5_board_display_ready(void)
{
  return s_display_ready;
}

extern "C" int m5_board_display_width(void)
{
  return s_display_ready ? (int)M5.Display.width() : 0;
}

extern "C" int m5_board_display_height(void)
{
  return s_display_ready ? (int)M5.Display.height() : 0;
}

extern "C" void m5_board_display_clear(uint16_t color)
{
  if (!s_display_ready) {
    return;
  }
  M5.Display.fillScreen(color);
}

extern "C" void m5_board_display_set_text_color(uint16_t fg, int32_t bg)
{
  if (!s_display_ready) {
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
  if (!s_display_ready) {
    return;
  }
  M5.Display.setTextSize(size);
}

extern "C" void m5_board_display_set_cursor(int16_t x, int16_t y)
{
  if (!s_display_ready) {
    return;
  }
  M5.Display.setCursor(x, y);
}

extern "C" void m5_board_display_print(const char *text)
{
  if (!s_display_ready || text == nullptr) {
    return;
  }
  M5.Display.print(text);
}
