# picoruby-m5 の雛形と Display（文字表示）（DEV-148）

日付: 2026-12-03

## 結論

- 自作 mrbgem `firmware/mrbgems/picoruby-m5/` を追加し、CoreS3 向け build_config に組み込んだ
- M5Unified / M5GFX の C++ は従来どおり `m5_board` に置き、Display 用の C API を増やした。gem は宣言ヘッダと mruby バインディングだけ持ち、`ports/esp32` は置いていない（実装の転送ラッパにしかならないため）
- Ruby から `M5::Display` で画面クリア・文字色・サイズ・カーソル・print/println ができることを実機で確認した

## 構成

| ファイル | 中身 |
|---|---|
| `firmware/components/m5_board/include/m5_board.h` | `m5_board_display_*` と `ready` を追加 |
| `firmware/components/m5_board/m5_board.cpp` | `M5.Display` への薄い C API。`M5.begin()` 後に ready |
| `firmware/mrbgems/picoruby-m5/` | mrbgem（`include/m5.h`、`src/mruby/m5.c`、`mrblib/m5.rb` など） |
| `firmware/components/picoruby-esp32/build_config/xtensa-esp-picoruby.rb` | `conf.gem gemdir: .../picoruby-m5` |
| `firmware/components/picoruby-esp32/CMakeLists.txt` | `PRIV_REQUIRES` に `m5_board`（`libmruby.a` の未解決シンボル用） |
| `firmware/app/display_hello.rb` | 検証用デモ |

起動スプラッシュ（`quick-quotes-quill` / `R2P2 starting...`）は `m5_board_init()` に残している。デモは `clear` して上書きする。

## Ruby API

```ruby
require "m5"

M5::Display.clear                       # 既定は黒
M5::Display.clear(0x001F)
M5::Display.set_text_color(0xFFFF)      # fg のみ（背景なし）
M5::Display.set_text_color(0xFFFF, 0x0000)
M5::Display.set_text_size(2)
M5::Display.set_cursor(0, 0)
M5::Display.print("hello")
M5::Display.println("world")
M5::Display.width
M5::Display.height
M5::Display.ready?
```

色は RGB565 の Integer。`set_text_color` の第2引数省略時は C 側で `M5_BOARD_DISPLAY_BG_NONE`（`-1`）を渡し、M5GFX の `setTextColor(fg)` 相当にする。

## ports を置かない理由

ESP32 固有の実装はすでに `m5_board`（C++）にある。gem の `ports/esp32/*.c` を置くと `m5_board_*` への転送だけになり、しかも CMake の `SRCS` へ手書き追加が要る。宣言は gem の `include/m5.h`、実装は `m5_board.cpp`、最終リンクで解決する形にした。

## 実機確認

CoreS3 Lite を USB-C で直結して確認した。

1. `mise run fw:build` → `mise run fw:flash`（storage 含む全領域）
2. シェルが `\x1b[5n`（DSR）待ちで止まる場合があるため、シリアルから `\x1b[0n` を返して `$>` を出したうえで `mise run fw:put firmware/app/display_hello.rb`
3. `./display_hello.rb` を実行し、シリアルに `drew on LCD 320x240` が出た。LCD 上の起動スプラッシュは消え、Ruby が描いた文字に差し替わった
4. シェルのプロンプトは実行後も復帰した（picoruby_task からの描画でシェルが死なないこと）

内蔵 I2C はデモでも `I2C.new` を開いていない。Touch / Power / Rtc / Speaker は未実装（DEV-149〜151）。
