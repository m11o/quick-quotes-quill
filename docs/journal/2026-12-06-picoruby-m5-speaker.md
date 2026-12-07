# picoruby-m5 に Speaker（ビープ）を追加（DEV-151）

日付: 2026-12-06

## 結論

- `M5::Speaker.tone(frequency_hz, duration_ms)` を追加し、CoreS3 Lite で Ruby からビープ音を鳴らした。実際に音が聞こえることも確認した
- M5Unified の再生受付結果を `true` / `false` で返す。これは音が実際に聞こえたことの保証ではない
- マイクとスピーカーの I2S 切り替えは録音側の課題とし、今回は実装していない

## 構成と API

| ファイル | 中身 |
|---|---|
| `firmware/components/m5_board/m5_board.cpp` / `include/m5_board.h` | M5Unified の `Speaker.tone` を呼ぶ C API |
| `firmware/mrbgems/picoruby-m5/` | mruby バインディング、宣言、RBS、README |
| `firmware/app/speaker_beep.rb` | 1 kHz・200 ms の確認用デモ |
| `firmware/test/m5_speaker_test.rb` | 実機での引数・境界値の確認 |

```ruby
require "m5"

M5::Speaker.tone(1000, 200) # 1 kHz、200 ms。受付時 true
```

周波数と長さは整数 Hz / ms。型が整数以外なら `TypeError`、値が範囲外または再生を受け付けられない場合は `false`。再生は非同期で、`true` はキューへの受付を示す。

## 入力検証で対応した点

- 最初の実装は mruby の `mrb_get_args` の `i` を使っていたため、小数が整数に変換され、大きな整数は範囲チェック前に `RangeError` になった。整数の型確認と大きな整数を含む範囲確認を先に行うよう変更した
- M5Unified 0.3.1 の `tone` は `duration * frequency / 1000` を整数の波形繰り返し回数に変換する。この値が 0 だと内部で無期限再生扱いになるため、1 周期未満は `false` にする。変換後の回数が `uint32_t` に収まらない組み合わせも拒否する
- 周波数は 1..524287 Hz、長さは 1..2147483647 ms を受け付ける。上限は M5Unified の内部数値変換と mruby 側の整数変換を安全に扱うための制約であり、全範囲が可聴であるという意味ではない

## 実機確認

CoreS3 Lite を USB-C で接続した。書き込み前に実機のパーティション表がビルド済みのものと一致することを確認し、`rake flash_factory` でアプリ領域のみを書き込んだ。ストレージ領域の書き換えは行っていない。

1. 最初のシリアル操作ではシェル起動前にコマンドを送り、Ruby ではなくシェルで実行されて失敗した。起動後に `irb` へ入り直して実行した
2. `M5::Speaker.tone(1000, 1000)` は `true` を返したが、最初は音を確認できなかった。受付結果だけでは音が出たか判断できない
3. 一時的な診断ログで Speaker の設定とアンプの I2C レジスタが読めることを確認し、1 kHz・2 秒を再生。音が聞こえることを確認した。初回に確認できなかった原因は特定していない
4. 診断ログを取り除いた通常版でも、同じビープ音が聞こえることを確認した
5. 入力検証の変更後にビルド・アプリ領域を書き込み。`firmware/test/m5_speaker_test.rb` の各行を実機の irb で実行し、ゼロ・負値・大きな整数・1 周期未満・非整数・1 周期・通常値の結果が期待どおりだった

テストは `mise run fw:put firmware/test/m5_speaker_test.rb /home/m5_speaker_test.rb` で転送し、端末のシェルから `./m5_speaker_test.rb` としても実行できる。検証変更後の通常音については再生受付を確認したが、音を聞いた確認は変更前の通常版で行った。
