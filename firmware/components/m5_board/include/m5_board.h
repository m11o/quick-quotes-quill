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

// picoruby-m5 用 C API。m5_board_init() 前は no-op / false / 0 を返す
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
// 電池なし・取得失敗は -1
int m5_board_power_battery_level(void);
int m5_board_power_battery_voltage(void);
bool m5_board_power_charging(void);

// 正の周波数 (Hz) と有限の長さ (ms) でビープをキューする。無効値・未初期化時は false
bool m5_board_speaker_tone(int64_t frequency_hz, int64_t duration_ms);

// RTC は UTC で保持する。時刻は unix 秒でやり取りする
bool m5_board_rtc_ready(void);
// I2C 失敗、または電圧低下フラグ（時刻不定）のとき false
bool m5_board_rtc_get_unixtime(int64_t *out);
// RTC とシステム時計の両方を合わせる。範囲外・I2C 失敗は false
bool m5_board_rtc_set_unixtime(int64_t unixtime);

#ifdef __cplusplus
}
#endif
