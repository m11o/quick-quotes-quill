#pragma once

#ifdef __cplusplus
extern "C" {
#endif

// M5Unified で CoreS3 を初期化し、LCD に起動画面を描く。R2P2 を起動する前に app_main から呼ぶ
void m5_board_init(void);

#ifdef __cplusplus
}
#endif
