#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// m5_board Display C API の宣言ミラー。実装は components/m5_board（C++ / M5Unified）
#ifndef M5_BOARD_DISPLAY_BG_NONE
#define M5_BOARD_DISPLAY_BG_NONE ((int32_t)-1)
#endif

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
