#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// m5_board C API の宣言ミラー。実装は components/m5_board（C++ / M5Unified）
#ifndef M5_BOARD_DISPLAY_BG_NONE
#define M5_BOARD_DISPLAY_BG_NONE ((int32_t)-1)
#endif

void m5_board_update(void);

bool m5_board_display_ready(void);
int m5_board_display_width(void);
int m5_board_display_height(void);
void m5_board_display_clear(uint16_t color);
void m5_board_display_set_text_color(uint16_t fg, int32_t bg);
void m5_board_display_set_text_size(uint8_t size);
void m5_board_display_set_cursor(int16_t x, int16_t y);
void m5_board_display_print(const char *text);

bool m5_board_touch_ready(void);
bool m5_board_touch_pressed(void);
bool m5_board_touch_was_pressed(void);
bool m5_board_touch_was_released(void);
int m5_board_touch_x(void);
int m5_board_touch_y(void);

bool m5_board_power_ready(void);
bool m5_board_power_battery_present(void);
int m5_board_power_battery_level(void);
int m5_board_power_battery_voltage(void);
bool m5_board_power_charging(void);

bool m5_board_speaker_tone(int64_t frequency_hz, int64_t duration_ms);

bool m5_board_rtc_ready(void);
bool m5_board_rtc_get_unixtime(int64_t *out);
bool m5_board_rtc_set_unixtime(int64_t unixtime);

#ifdef __cplusplus
}
#endif
