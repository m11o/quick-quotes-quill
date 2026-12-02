#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// set_text_color の第2引数省略時。M5GFX の setTextColor(fg) のみ呼ぶ
#define M5_BOARD_DISPLAY_BG_NONE ((int32_t)-1)

// M5Unified で CoreS3 を初期化し、LCD に起動画面を描く。R2P2 を起動する前に app_main から呼ぶ
void m5_board_init(void);

// picoruby-m5 用 Display C API。m5_board_init() 前は no-op / 0 を返す
bool m5_board_display_ready(void);
int m5_board_display_width(void);
int m5_board_display_height(void);
void m5_board_display_clear(uint16_t color);
void m5_board_display_set_text_color(uint16_t fg, int32_t bg);
void m5_board_display_set_text_size(uint8_t size);
void m5_board_display_set_cursor(int16_t x, int16_t y);
void m5_board_display_print(const char *text);

#ifdef __cplusplus
}
#endif
