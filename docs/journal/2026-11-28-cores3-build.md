# CoreS3 向けのビルド設定とビルド・書き込みタスク（DEV-145）

日付: 2026-11-28

## 結論

- CoreS3 向けの sdkconfig は、upstream の fragment に `sdkconfigs/cores3`（Flash 16MB）を足して `SDKCONFIG_DEFAULTS` で組み合わせる
- パーティションは upstream の `partitions.csv` のまま使う
- ビルド・書き込み・モニタは mise タスク（`fw:*`）にまとめた。DEV-144 で手作業だった環境の準備は `scripts/firmware-env.sh` に入れた
- upstream のファイルは改変せず、新規ファイルの追加だけで済ませた（subtree pull で競合しないように）

## sdkconfig

```
SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfigs/usb_console;sdkconfigs/spiram_quad;sdkconfigs/cores3"
```

後ろのファイルの値が優先される。

| ファイル | 内容 | 理由 |
|---|---|---|
| `sdkconfig.defaults`（upstream） | Flash 4MB、カスタムパーティション、mbedtls など | R2P2-ESP32 の共通設定 |
| `sdkconfigs/usb_console`（upstream） | USB-Serial/JTAG をプライマリコンソールにする | CoreS3 には USB-UART 変換チップがなく、ESP32-S3 内蔵の USB-Serial/JTAG しかない。既定ではこれは出力専用のセカンダリコンソールで、R2P2 シェルに入力できない |
| `sdkconfigs/spiram_quad`（upstream） | PSRAM を Quad モードで有効にする | CoreS3 の PSRAM 8MB は Quad SPI。upstream README も CoreS3 には `spiram_quad` を指定している（`spiram` は Octal 用） |
| `sdkconfigs/cores3`（追加） | `CONFIG_ESPTOOLPY_FLASHSIZE_16MB=y` | `sdkconfig.defaults` の 4MB を上書きする |

生成された `firmware/sdkconfig` の該当部分（抜粋）:

```
CONFIG_ESPTOOLPY_FLASHSIZE_16MB=y
CONFIG_SPIRAM=y
CONFIG_SPIRAM_MODE_QUAD=y
CONFIG_SPIRAM_TYPE_AUTO=y
CONFIG_SPIRAM_SPEED_40M=y
CONFIG_SPIRAM_USE_MALLOC=y
CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y
CONFIG_ESP_CONSOLE_SECONDARY_NONE=y
```

PSRAM の速度（既定 40MHz）と Flash の QIO 化は今回は触っていない。録音の検証で帯域が足りなければ見直す。

## パーティション

upstream の `partitions.csv` のまま。Flash 16MB のうち先頭の約3MB だけを使い、残りは未使用。

| パーティション | 中身 | 今後の伸び |
|---|---|---|
| nvs (24KB, 0x9000) | ESP-IDF のキーバリュー領域。WiFi の内部データなど | Phase 2 で WiFi 認証情報の暗号化保存に使う予定 |
| phy_init (4KB, 0xf000) | RF キャリブレーションデータ | なし |
| factory (2MB, 0x10000) | アプリ本体 `R2P2-ESP32.bin`（ESP-IDF + PicoRuby VM + C で組み込む mrbgem）。OTA のスロットはなく、唯一の app 領域 | M5Unified / M5GFX、録音・アップロードの mrbgem、WiFi / TLS で大きく伸びる。最初に溢れるのはここ |
| storage (1MB, 0x210000) | LittleFS。`firmware/storage/` から作るイメージで、R2P2 シェルのルートファイルシステム（`/bin` のシェルコマンド、`/etc/init.d/r2p2`、`/etc/network/wifi.yml`、`/home` に転送する Ruby アプリ、`/var/log`） | Ruby アプリは数十KB規模なので 1MB で足りる。録音データは microSD に置くので使わない |

CoreS3 向けの設定でビルドした app は 0x1740a0 bytes（約1.45MB）で、factory の 27% が空いている。

- 拡張の判断基準: factory の空きが 10% を切ったら、CoreS3 用のパーティション表（`partitions_cores3.csv`）を作って factory を広げる
- その際、`rakelib/flash.rake` が storage の位置を `STORAGE_OFFSET = 0x210000` で決め打ちしているので、`rake flash_storage` が壊れないよう対応が必要
- パーティション表を変えると全領域の書き込みになり、storage の `/home` などは初期化される

## タスク

| タスク | 中身 |
|---|---|
| `mise run fw:setup` | `rake setup_esp32s3`（clean → ホスト側の mruby のビルド → `idf.py set-target esp32s3`） |
| `mise run fw:build` | 必要ならセットアップしてから `rake picoruby:build` |
| `mise run fw:flash` | `rake flash` |
| `mise run fw:monitor` | `rake monitor` |
| `mise run fw:run` | 必要ならセットアップしてから `rake picoruby:build flash monitor` |

`scripts/firmware-env.sh` が行うこと（理由は [2026-11-28-r2p2-esp32-import.md](2026-11-28-r2p2-esp32-import.md) の「つまずいた点」）:

1. ESP-IDF の有効化前に、picoruby の gem を `bundle install` する
2. ESP-IDF を有効化し、esp-clang を PATH から外す
3. Homebrew の `openssl@3` を `LIBRARY_PATH` / `CPATH` に入れる
4. `SDKCONFIG_DEFAULTS` を設定し、`firmware/` に移動する

VM は DEV-144 でビルドを確認した PicoRuby（mruby）に固定した。

### sdkconfig の作り直しを自動化した

ESP-IDF は既存の `sdkconfig` の値を優先するので、`SDKCONFIG_DEFAULTS` や fragment を変えてもそのままでは反映されない（upstream README も「変えたら sdkconfig を消して作り直す」としている）。`rake setup_esp32s3` の `idf.py set-target` が sdkconfig を作り直すので、`fw:build` と `fw:run` は次のときに自動でセットアップからやり直す。

- `firmware/sdkconfig` がない
- 前回のセットアップ時と `SDKCONFIG_DEFAULTS` が違う（`firmware/build/.fw-sdkconfig-defaults` に記録している）
- 使っている fragment が前回のセットアップ後に変更された

なお `rake deep_clean` は `idf.py fullclean` で build/ を消すだけで、sdkconfig は消さない。

build/ と一緒に `rake flash` の書き込み記録（`build/flashed_images.json`）も消えるので、セットアップをやり直した後の最初の `rake flash` は全領域の書き込みになり、storage の `/home` などは初期化される。記録を残しても、bootloader はビルド時刻を埋め込む（起動ログの `boot: compile time ...`）ので作り直すとダイジェストが変わり、アプリだけの書き込みにはならない。1コマンドで進められるよう確認は挟まず、`fw_setup` の最後に警告を出すだけにした。今の storage にはリポジトリから転送し直せる Ruby アプリしか置かないので、それで足りると判断した。

### Ruby を mise で管理するようにした

DEV-144 では asdf の Ruby 4.0.1 でビルドしていたが、`firmware/.ruby-version` は 4.0.6。再現性のため `mise.toml` に `ruby = "4.0.6"` を足した。mise は ruby-build でソースからビルドするので、初回の `mise install` に3分ほどかかる。

ホスト向けの mrbc がリンクする `openssl@3` も `Brewfile` に足した。

## ビルド確認

- `mise run fw:build`（初回、セットアップ込み）が通った
- 2回目の `mise run fw:build` はセットアップを省き、3秒で終わった
- `ensure_setup` が、fragment の変更と `SDKCONFIG_DEFAULTS` の変更を検出してセットアップからやり直すことを確認した
- `rake` を失敗させるスタブで、セットアップが失敗するとビルドに進まず、スタンプも残らないことを確認した

## 実機確認

CoreS3 Lite を USB-C で直結し、`mise run fw:run` の1コマンドでビルドから書き込み・モニタまで進んだ。初回はアプリ以外も含めて全領域を書き込んだ（bootloader 0.2秒、app 7.7秒、storage 3.6秒）。

```
I (26) boot.esp32s3: SPI Flash Size : 16MB
I (26) boot: ## Label            Usage          Type ST Offset   Length
I (26) boot:  0 nvs              WiFi data        01 02 00009000 00006000
I (27) boot:  1 phy_init         RF data          01 01 0000f000 00001000
I (27) boot:  2 factory          factory app      00 00 00010000 00200000
I (28) boot:  3 storage          Unknown data     01 83 00210000 00100000
...
I (313) esp_psram: Found 8MB PSRAM device
I (314) esp_psram: Speed: 40MHz
I (1989) esp_psram: SPI SRAM memory test OK
...
I (2001) esp_psram: Adding pool of 8192K of PSRAM memory to heap allocator
I (2002) spi_flash: flash io: dio
...
Starting shell...
$>
```

- PSRAM 8MB が認識され、ヒープに追加された
- Flash は 16MB として起動した
- USB-Serial/JTAG のコンソールで R2P2 シェルのプロンプトが出た
- 起動時の PSRAM のメモリテスト（`CONFIG_SPIRAM_MEMTEST`、既定で有効）に約1.7秒かかっている。起動時間を詰めるときは無効化を検討する

## 詰まりどころ

### `&&` の途中で呼ぶ関数では errexit が効かない

タスクは `ensure_setup && rake picoruby:build` の形で書いている。bash の仕様で、`&&` リストの最後以外のコマンドの中では `set -e` が無視される。そのため最初の版では、`rake setup_esp32s3` が失敗してもスタンプが書かれ、次回からセットアップ済みと扱われてしまった。`fw_setup` では失敗を `|| return` で明示的に返し、スタンプは最初に消しておくようにした（中断にも備える）。

### worktree では mise が親ディレクトリの mise.toml まで読む

Claude Code の worktree（`.claude/worktrees/<name>`）はメインのチェックアウトの中にあるため、mise は上の階層をたどってメインの `mise.toml` も読む。メインのチェックアウトを `mise trust` していないと、worktree 内の mise がエラーで止まる。`MISE_CEILING_PATHS` に worktree の親ディレクトリを指定すると、それより上は読まれなくなる。
