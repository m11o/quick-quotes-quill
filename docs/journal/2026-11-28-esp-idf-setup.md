# 2026-11-28 ESP-IDF v5.5.4 を Mac にネイティブ導入する

DEV-143。ビルド環境を再現できる手順を確立し、CoreS3 に hello_world を書き込んでシリアル出力を確認するところまで。

## 環境

- Mac（Apple Silicon）、macOS 26.6
- mise 2026.2.24、Homebrew
- M5Stack CoreS3 Lite（ESP32-S3 rev v0.2）を USB-C で直結

## 方針

- macOS の Docker は USB シリアルをコンテナに渡せないため、ESP-IDF はネイティブで入れる
- ESP-IDF 本体は公式の ESP-IDF Installation Manager（EIM）で `~/.espressif` に入れる
  - VSCode の ESP-IDF 拡張も R2P2-ESP32 のネイティブビルド手順も EIM の配置を前提にしている
- PC を買い替えても同じ環境を作れるよう、ホスト側のツールは `mise.toml` で固定する。mise で入らないものだけ `Brewfile` に置く
- ESP-IDF は v5.5.4 に固定する。R2P2-ESP32 の Docker ビルドの既定タグが v5.5.4 で、上流で検証済みの組み合わせに揃えるため（v5.5 系の最新は v5.5.6）

## 手順

```bash
mise trust && mise install          # Python 3.12.16 / cmake 3.30.2 / ccache / EIM CLI
mise run idf:install                # brew bundle（dfu-util）→ eim install
source ~/.espressif/tools/activate_idf_v5.5.4.sh
idf.py --version                    # ESP-IDF v5.5.4
```

hello_world の書き込み:

```bash
mkdir -p ~/esp
cp -R $IDF_PATH/examples/get-started/hello_world ~/esp/hello_world
cd ~/esp/hello_world
idf.py set-target esp32s3
idf.py build
idf.py -p /dev/cu.usbmodemXXXX flash monitor   # 終了は Ctrl-]
```

`idf:install` は初回で約15分かかった（submodule の取得、ツール類約880MB のダウンロードと展開、Python 仮想環境の作成）。

## 結果

```
I (24) boot: ESP-IDF v5.5.4 2nd stage bootloader
...
Hello world!
This is esp32s3 chip with 2 CPU core(s), WiFi/BLE, silicon revision v0.2, 2MB external flash
Minimum free heap size: 392256 bytes
Restarting in 10 seconds...
```

hello_world はシリアルに出力するだけで、CoreS3 の LCD には何も表示されない。LCD に出すには電源 IC（AXP2101）と LCD コントローラの初期化が必要で、M5Unified / M5GFX の導入時に扱う。

## 詰まりどころ

### EIM の CLI を mise で入れると Linux 版が落ちてくる

EIM は mise の registry に無いので github バックエンド（`github:espressif/idf-im-ui`）で入れる。同じリリースに GUI 版と CLI 版、各 OS 向けのアセットが並んでおり、`asset_pattern = "eim-cli-*"` だと macOS なのに `eim-cli-linux-aarch64-aarch64.pkg.tar.zst` が選ばれた。

`[tools."github:espressif/idf-im-ui".platforms]` でプラットフォームごとにファイル名を指定して解決した。

### EIM の前提条件チェックで dfu-util を要求される

dfu-util は DFU 方式での書き込み用で、USB-Serial/JTAG 経由で書き込む CoreS3 では使わない。それでも EIM の前提条件チェックで止まる。mise では入らないため `Brewfile` に置き、`idf:install` の最初に `brew bundle` を実行するようにした。

`--skip-prerequisites-check true` でも回避できるが、git など他の確認もまとめて飛ぶので採用しなかった。

### EIM の前提条件チェックで PATH 上の cmake を要求される

EIM は ESP-IDF 用の cmake 3.30.2 と ninja 1.12.1 を `~/.espressif/tools` に自分で入れ、activate 後はそちらが使われる。そのため mise から cmake を外したところ、前提条件チェックで `["cmake"]` が足りないと言われて止まった（ninja は要求されない）。

mise に cmake を戻し、EIM が入れるものと同じ 3.30.2 に揃えた。どちらが PATH の先にあっても同じバージョンになる。

当初は mise で cmake 3.31 を入れるつもりだった。CMake 4 は古い `cmake_minimum_required` との互換を切っているため、4 系は避ける。

### EIM がカレントディレクトリに絶対パス入りの設定ファイルを書き出す

`eim install` は最後に、使った設定を `eim_config.toml` としてカレントディレクトリに保存する。中身は `/Users/<ユーザー名>/.espressif` などの絶対パスで、そのままではリポジトリに置けない。

リポジトリの `eim_config.toml` にはパスを書かず（既定の `~/.espressif` に任せる）、`eim install -c eim_config.toml` で読ませる。保存先は `--config-file-save-path $HOME/.espressif/eim_config.toml` で外に逃がし、リポジトリのファイルが上書きされないようにした。

### ESP-IDF の Python 仮想環境が mise の Python を直接参照する

`~/.espressif/tools/python/v5.5.4/venv/pyvenv.cfg` の `home` が `~/.local/share/mise/installs/python/3.12.16/bin` を指している。mise で Python のパッチバージョンが上がって 3.12.16 が消えると仮想環境が壊れるため、`python = "3.12.16"` と完全に固定した。

Homebrew の Python は 3.14 で、ESP-IDF の要件（3.9 以上）は満たすが、依存パッケージの対応状況が読めないので使わなかった。

### 環境変数 IDF_VERSION は ESP-IDF 自身が使う

最初は mise の `[env]` に `IDF_VERSION = "v5.5.4"` を置いていたが、activate スクリプトも `IDF_VERSION=5.5.4` を設定する。値の形式も違い、上書きし合うおそれがあるため廃止し、バージョンは `eim_config.toml` だけに書いた。

### EIM は既定で利用データを送信する

`--do-not-track` の既定値は `false`。`idf:install` では `--do-not-track true` を付けている。

### 気にしなくてよい警告

- `Error: No such command 'cooking'.` と `Downloading required components failed.`: コンポーネントを `~/.espressif/tools` に事前キャッシュする処理の失敗。ビルド時にコンポーネントレジストリから取得されるので、hello_world のビルドには影響しなかった
- 2回目以降の `Refusing to initialize the non-empty directory`: 既存のインストールを検出して再試行した結果で、最終的に成功する

## シリアルポート

- 接続すると `/dev/cu.usbmodem21101` が増える（末尾の番号は挿す USB ポートで変わる）
- USB 上は `USB JTAG_serial debug unit`（VID 0x303A / PID 0x1001）。ESP32-S3 内蔵の USB-Serial/JTAG なのでドライバは不要
- 書き込み時にリセットボタンでダウンロードモードに入れる操作は不要だった。`idf.py flash` が自動でリセットする
- 見つからないときは充電専用ケーブルを疑う

## 後続タスクへのメモ

- hello_world の既定設定は Flash 2MB で、起動時に `Detected size(16384k) larger than the size in the binary image header(2048k)` と警告が出る。CoreS3 の 16MB を使うには `CONFIG_ESPTOOLPY_FLASHSIZE_16MB` を設定する
- PSRAM（8MB）も既定では無効。録音のリングバッファで使うので `CONFIG_SPIRAM` を有効にする
- どちらも R2P2-ESP32 を取り込む DEV-144 で sdkconfig として扱う
- VSCode の ESP-IDF 拡張（`espressif.esp-idf-extension`）は未設定。「ESP-IDF: Select Current ESP-IDF Version」で EIM の v5.5.4 を選べるはずだが未検証
