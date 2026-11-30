# M5Unified / M5GFX と R2P2 の同居検証（DEV-147）

日付: 2026-11-30

## 結論

- M5Unified / M5GFX はそのまま R2P2 と同居できた。撤退ライン（M5Unified の初期化部分だけを移植する）は使っていない
- M5Unified の初期化は、自前のコンポーネント `firmware/components/m5_board/` に C++ で書き、C から呼べる `m5_board_init()` で公開した。`app_main` で R2P2 を起動する前に呼ぶ
- 必要だった設定変更は、main タスクのスタックを増やすことだけだった（`sdkconfigs/cores3` で `CONFIG_ESP_MAIN_TASK_STACK_SIZE=8192`）
- バージョンは M5Unified / M5GFX とも 0.3.1 に固定した。issue には v0.3.0 と書いたが、検証の前日（2026-11-29）に両方 0.3.1 が出ていたので、最新のパッチに揃えた

## 構成

| ファイル | 中身 |
|---|---|
| `firmware/components/m5_board/idf_component.yml` | `m5stack/m5unified` と `m5stack/m5gfx` を `==0.3.1` で固定 |
| `firmware/components/m5_board/m5_board.cpp` | `M5.begin()` → LCD に起動画面を描く。前後のヒープとスタックの残りをログに出す |
| `firmware/components/m5_board/include/m5_board.h` | `void m5_board_init(void);`（`extern "C"`） |
| `firmware/main/main.c`（upstream） | `picoruby_esp32()` の前に `m5_board_init()` を呼ぶ |
| `firmware/main/CMakeLists.txt`（upstream） | `REQUIRES` に `m5_board` を追加 |
| `firmware/sdkconfigs/cores3` | main タスクのスタックを 8192 に |

- 別コンポーネントにしたのは、picoruby の gem のポート実装が C しか拾わない（`ports/esp32/*.c`）ため。DEV-148 の picoruby-m5 も、C++ の M5Unified はこのコンポーネント側に置き、gem からは C の API で呼ぶ形になる見込み
- 依存の宣言は `m5_board` 側の `idf_component.yml` に置き、upstream の `main/idf_component.yml` は触っていない。upstream のファイルの変更は `main/main.c` と `main/CMakeLists.txt` の数行だけ
- M5Unified 0.3.1 は M5GFX を `>=0.3.1` で要求する。`dependencies.lock` は upstream の `.gitignore` の対象でコミットされないため、M5GFX も `==0.3.1` で明示的に固定した
- コンポーネントの実体はビルド時に `firmware/managed_components/` に落ちてくる（これも `.gitignore` の対象）

## 衝突しうる点の確認

| 観点 | R2P2 側 | M5Unified / M5GFX 側 | 結果 |
|---|---|---|---|
| I2C ドライバ | `picoruby-i2c` は新ドライバ（`driver/i2c_master.h`） | M5GFX は `__has_include(<driver/i2c_master.h>)` で新ドライバを選び、`i2c_new_master_bus` を使う | 旧ドライバとの混在（ESP-IDF が起動時に abort する組み合わせ）にはならない。起動して問題なし |
| I2S | 使っていない | Speaker / Mic は新ドライバ（`driver/i2s_std.h`）。`M5.begin()` では開始しない | 問題なし |
| SPI | `picoruby-spi` は Ruby から使ったときだけバスを初期化する | LCD に SPI を使う | 起動時は問題なし |
| コンソール | USB-Serial/JTAG | `Serial.begin` は Arduino のビルドでだけ呼ぶ | シェルの入出力に影響なし |
| ヒープ | VM のヒープ 1MB を PSRAM から確保 | 内部 RAM を少し使う | 下の「計測値」 |
| スタック | — | `M5.begin()` は呼び出し元のタスクで動く | 既定の main タスクのスタックでは溢れた（下の「詰まりどころ」） |
| タスク | picoruby_task（`ESP_TASK_MAIN_PRIO`） | 初期化ではタスクを作らない | 別タスクから LCD を更新し続けても、シェルは止まらなかった |

## 計測値

ビルド後の app サイズ:

| | サイズ | factory 2MB の空き |
|---|---|---|
| 導入前（DEV-145） | 0x1740a0（約1.45MB） | 27% |
| 導入後 | 0x1a1910（約1.63MB） | 18% |

約186KB 増えた。DEV-145 で決めた基準（空きが 10% を切ったらパーティション表を作る）にはまだ余裕があるので、パーティションは変えていない。

起動ログ（`Machine.reboot` でソフトリセットして取得、抜粋。描画後の `after draw` の行は `after M5.begin` と同じ値なので省いた）:

```
I (2047) m5_board: before M5.begin: internal free=327831 largest=233472, dma largest=233472, psram free=8386192, stack hwm=6548
I (2087) board_detect_m5: ILI9342 read-back DDh:01 CBh:1c -> ILI9342E
I (2087) M5GFX: [Autodetect] board_M5StackCoreS3
I (2807) m5_board: after M5.begin: internal free=323639 largest=233472, dma largest=233472, psram free=8385100, stack hwm=4532
I (2807) m5_board: board=10, display=320x240
```

- `M5.begin()` は約760ms かかる。ボードは CoreS3 として自動判別された
- 内部 RAM は約4.1KB、PSRAM は約1.1KB 減った。内部 RAM の最大ブロック（DMA 可能）は 233KB のまま
- `M5.begin()` の中でスタックを約2KB 使う（残りが 6548 → 4532）。app_main に入った時点ですでに約1.6KB 使っている
- R2P2 の VM ヒープ（`free` コマンド）: total 1048576、used 約123KB で、導入前と変わらない

## 実機確認

CoreS3 Lite を USB-C で直結して確認した。

1. 起動すると LCD に「quick-quotes-quill」「R2P2 starting...」が出て、シリアルに R2P2 の `$>` プロンプトが出る
2. シェルで `free`、`ls /home`、`uptime` が動く
3. `mise run fw:put firmware/app/hello.rb` で転送し、`./hello.rb` が動く（LittleFS と PicoModem の転送も影響なし）
4. `irb` で式を評価できる
5. 一時的に、1秒ごとに LCD のカウンタを書き換える FreeRTOS タスク（スタック 4096、優先度 1、CPU1）を足して確かめた（コミットはしていない）
   - シェルの操作中も、irb で `20000.times { ... }` を回している間も、LCD のカウンタは進み続けた（目視とログの両方で確認）
   - シェルの応答も止まらなかった
   - そのタスクのスタックの残りは約2KB、内部 RAM の空きは 315KB 前後で安定していた

## 詰まりどころ

### main タスクのスタックが足りず、`M5.begin()` の中で落ちた

最初は既定の `CONFIG_ESP_MAIN_TASK_STACK_SIZE=3584` のまま、app_main から `M5.begin()` を呼んだ。M5GFX の I2C 初期化で `LoadProhibited` になって再起動を繰り返した。

```
I (2047) m5_board: before M5.begin: ... stack hwm=1940
I (2087) M5GFX: [Autodetect] board_M5StackCoreS3
Guru Meditation Error: Core  0 panic'ed (LoadProhibited). Exception was unhandled.
```

バックトレースは `i2c_new_master_bus` → `esp_intr_alloc` → `find_desc_for_source`（`intr_alloc.c`）で、割り込みの管理リストを壊れたポインタでたどっていた。呼び出し前のスタックの残りが 1940 bytes で、`M5.begin()` は約2KB 使うので、スタックが溢れて隣のメモリを壊したと判断した。スタックの溢れの検出（canary）はタスクの切り替え時にしか働かないため、先に壊れたデータを踏んで落ちる。

`sdkconfigs/cores3` で 8192 に増やして解決した。`M5.begin()` の後でも 4.5KB 残る。

## DEV-148 以降への注意点

- CoreS3 の内部 I2C（電源 IC の AXP2101、IO エキスパンダの AW9523、RTC など）は、`M5.begin()` が新ドライバでバスを作って持ち続ける。Ruby の `I2C.new` で同じポートのバスを作ろうとすると、`i2c_new_master_bus` が失敗する見込み（未確認）。内部 I2C のデバイスには、Ruby の I2C ではなく picoruby-m5 経由で触る
- LCD と microSD は SPI バスを共有する。microSD を使うときのバスの扱いは録音（picoruby-recorder）側で検討する
- Ruby から描画するときは picoruby_task から M5GFX を呼ぶことになる。今回の検証は別タスクからの描画で、picoruby_task からの呼び出しは DEV-148 で確かめる
- `m5_board_init()` はボードの判別結果を検査していない（ログに `board=` を出すだけ）。判別に失敗しても R2P2 はそのまま起動し、LCD が出ないだけになる。Ruby から LCD を使い始めるときに、失敗の扱いを決める
- `CONFIG_FREERTOS_HZ` は 100 のまま。R2P2 の `MRB_TICK_UNIT=10` がこれを前提にしているので変えていない。M5Unified の `delay` は 10ms 単位になる
