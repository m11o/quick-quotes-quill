# picoruby-m5 に Touch（タッチ座標）を追加（DEV-149）

日付: 2026-12-03

## 結論

- `m5_board` に `M5.update` と touch の薄い C API を追加し、`picoruby-m5` から `M5.update` / `M5::Touch` として Ruby に公開した
- Display と同じく `ports/esp32` は置かず、宣言は gem の `include/m5.h`、実装は `m5_board.cpp`
- CoreS3 の `M5.Touch` / `Touch_FT5x06` は GPIO21（AW9523 INT）ゲート付きのため、素の `getDetail()` だと INT が立たず常に空になる。`m5_board_update` では FT6336（0x38）を `In_I2C` 直読みして状態を持つ
- 実機: `touch=1`、FT6336 ID（CIPHER=0x64 / FIRM=0x12 / VEND=0x11）、押下座標まで確認済み（手順は下記）

## 構成

| ファイル | 中身 |
|---|---|
| `firmware/components/m5_board/include/m5_board.h` | `m5_board_update` / `m5_board_touch_*` |
| `firmware/components/m5_board/m5_board.cpp` | FT6336 直読みの poll + `M5.update()`。edge / x / y は自前キャッシュ |
| `firmware/mrbgems/picoruby-m5/` | バインディング・RBS・README |
| `firmware/app/touch_coords.rb` | LCD に座標を出す検証デモ |

## Ruby API

```ruby
require "m5"

M5.update                       # ループ先頭で 1 回。ゲッター内では呼ばない
M5::Touch.ready?
M5::Touch.pressed?
M5::Touch.was_pressed?
M5::Touch.was_released?
M5::Touch.x
M5::Touch.y
```

非押下時の `x`/`y` は M5Unified の最後のサンプル（未タッチだと `-1`）を返す。表示やヒットテストは `pressed?` でゲートする。

## 実機確認

CoreS3 Lite を USB-C で直結して確認した。

1. `mise run fw:build` → `mise run fw:flash`
2. シェルが `\x1b[5n` 待ちのときは `\x1b[0n` を返してから `mise run fw:put firmware/app/touch_coords.rb`
3. `./touch_coords.rb`（または検証用に `/home/app.rb` へ同梱して自動起動）で LCD に `touch coords`、シリアルに `touch_coords: ready (320x240)`
4. 画面タッチで LCD / シリアルに座標（例: `pressed x=147 y=171`）。離すと `released`
5. ブートログ: `touch=1`、`FT6336 init: id_ok=1 CIPHER=0x64 FIRM=0x12 VEND=0x11`

ブート直後のスプラッシュだけでは `M5.update` が走らないので、タッチしても表示は変わらない。デモを実行して確認する。

Power / Rtc / Speaker は未実装（DEV-150〜151）。
