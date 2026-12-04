# picoruby-m5 に Power（電池残量）と Rtc を追加（DEV-150）

日付: 2026-12-04

## 結論

- `m5_board` に Power（AXP2101）と RTC（BM8563）の薄い C API を追加し、`picoruby-m5` から `M5::Power` / `M5::Rtc` として Ruby に公開した
- RTC には **UTC** を保存する。`ntpdate` / `Machine.set_hwclock` と同じく unix 秒（UTC）で扱い、表示は Ruby 側で `ENV['TZ'] = "JST-9"` にする
- `m5_board_init()` で RTC からシステム時計を合わせるので、起動後は `Time.now` がそのまま RTC の時刻になる
- 初回の時刻設定は irb で `M5::Rtc.set(...)` を打つ（ホストからの同期タスクは作らない）
- 実機で、電池残量・時刻の LCD 表示と、約 20 分の電源断をまたいだ RTC の時刻保持を確認した（結果は下記）

## 構成

| ファイル | 中身 |
|---|---|
| `firmware/components/m5_board/include/m5_board.h` | `m5_board_power_*` / `m5_board_rtc_*` |
| `firmware/components/m5_board/m5_board.cpp` | AXP2101 / BM8563 を M5Unified 経由で読む。起動時に RTC → システム時計 |
| `firmware/mrbgems/picoruby-m5/` | バインディング・mrblib（`Rtc.now` / `Rtc.set`）・RBS・README |
| `firmware/app/power_rtc.rb` | 電池残量と現在時刻を LCD に出す検証デモ |

## Ruby API

```ruby
require "m5"

M5::Power.ready?            # PMIC（AXP2101）を認識しているか
M5::Power.battery_present?
M5::Power.battery_level     # 0..100 / nil（電池なし・取得失敗）
M5::Power.battery_voltage   # mV / nil
M5::Power.charging?         # 充電中のみ true

ENV['TZ'] = "JST-9"
M5::Rtc.ready?
M5::Rtc.now                 # Time / nil（I2C 失敗、または電圧低下フラグ）
M5::Rtc.set(Time.local(2026, 12, 4, 12, 0, 0))  # RTC とシステム時計の両方を更新
M5::Rtc.unixtime            # UTC unix 秒 / nil
```

Power のゲッターは都度 I2C で AXP2101 を読む。`M5.update` は不要。

## 設計メモ

- C 側は unix 秒（int64）だけを扱い、`Time` への変換は mrblib で行う。word boxing の fixnum は 31bit なので現在の unix 秒はすでに fixnum に収まらず、2038 年以降は Bignum になる。受け渡しは `mrb_int64_value` / `mrb_as_int64`（`picoruby-time` と同じ）
- RTC の値 → unix 秒は days-from-civil で計算した。`mktime` は TZ に依存し、M5Unified の `setSystemTimeFromRtc` も TZ を一時的に書き換えるため使っていない
- BM8563 の VL ビット（電源断で時刻が保証されない）が立っていれば「時刻不定」として `nil` を返し、起動時のシステム時計合わせもしない。`M5::Rtc.set` で書き込むと VL ビットはクリアされる
- 電池が `present` でないときは `battery_level` / `battery_voltage` を `nil` にする（AXP2101 は電池なしでも何かしらの値を返すため）

## 実機確認

CoreS3 Lite（電池あり）を USB-C で直結して確認した。手順は次のとおり。

1. `mise run fw:build` → `mise run fw:flash`
2. ブートログに `rtc=1 valid=... unixtime=...` と `pmic=... battery=... level=...` が出る
3. シェルで `irb` → `require "m5"; ENV['TZ']="JST-9"; M5::Rtc.set(Time.local(...))` が `true`。`M5::Rtc.now` / `Time.now` が設定値に追従する
4. `mise run fw:put firmware/app/power_rtc.rb` → `./power_rtc.rb` で LCD に電池残量 % / 電圧 / 充電状態 / 現在時刻
5. USB の抜き差しで `charging` / `not charging` が切り替わる（満充電中は USB 接続でも `not charging`）
6. 電源ボタンで電源オフ → USB を外して数分置く → 電源オン。時刻が経過分進んだ状態で保持されている
7. 境界値（irb で `M5::Rtc.set(t)` → `M5::Rtc.unixtime == t.to_i`）: 2028-02-29、2038-01-19 03:14:08 UTC（32bit 超え）、2099-12-31 23:59:59 UTC は読み戻せる。2100-01-01 は `false`。確認後に現在時刻へ戻す

### 結果

- 書き込み直後のブートログ: `rtc=1 valid=0 unixtime=0`（未設定で VL ビットが立っている）、`pmic=4 battery=2 level=100 voltage=4175mV charging=1`（`pmic=4` は AXP2101、`battery=2` は present）
- irb: `M5::Rtc.set(unix秒)` → `true`。`M5::Rtc.unixtime` / `M5::Rtc.now`（`2026-12-04 22:44:27 +0900`）/ `Time.now` が設定値に追従した。`M5::Power` は `[100, 4124, false]`
- 再起動後: `rtc=1 valid=1` になり、`Time.now` が起動直後から RTC の時刻を返した
- デモ: LCD とシリアルに `100% 4116mV not charging` と JST の時刻が 1 秒ごとに出た。満充電付近では USB 接続中でも `charging` / `not charging` が入れ替わる（AXP2101 の補充電）
- 電源断: 22:46 に電源ボタン長押しで電源オフ → USB を外して放置 → 23:07 に電源オン。ブートログ `valid=1 unixtime=1796393224` がホスト時刻と 1 秒以内で一致し、時刻は保持されていた
- 境界値（手順 7）は未実施

### 気づいた点

- `Time.now` は RTC より最大 1 秒遅れる。起動時に RTC の整数秒をそのままシステム時計に入れ、秒未満を 0 にしているため。録音ファイル名の用途では問題にしない
- シリアルポートを開くと CoreS3 がリセットされる（USB-Serial/JTAG）。スクリプトからシェルを操作するときは、`$>` が出るまで待ってから送る
