#include "m5_board.h"

#include <M5Unified.h>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

static const char *TAG = "m5_board";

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

  log_memory("after M5.begin");
  ESP_LOGI(TAG, "board=%d, display=%dx%d", (int)M5.getBoard(), (int)M5.Display.width(), (int)M5.Display.height());

  M5.Display.setTextSize(2);
  M5.Display.setCursor(0, 0);
  M5.Display.println("quick-quotes-quill");
  M5.Display.println("R2P2 starting...");

  log_memory("after draw");
}
