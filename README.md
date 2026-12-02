# quick-quotes-quill

> [!NOTE]
> このREADMEは方針段階の仮版です。各フェーズで詳細が決まり次第、正しい内容に修正します。

M5Stack CoreS3 Lite で動く会議用の単体録音デバイスです。本体だけで録音して microSD に保存し、録音後は WiFi でクラウドへ自動アップロードします。文字起こしと議事録の作成は、ローカルPCに常駐する AI Agent が skills を使って行います。

ファームウェアは PicoRuby（R2P2-ESP32）で書きます。

## 全体像

```
[CoreS3 Lite / PicoRuby]  録音 → microSD → WiFi で HTTPS PUT（チャンク分割）
        │
        ▼
[api/]                    受信 → クラウドストレージ（Dropbox / Google Drive）に保存
        │
        ▼
[ローカルPCの AI Agent]   定期的に取得 → skills で文字起こし → 議事録 Markdown
```

- デバイスは「録る・保存する・送る」に専念します
- API の責務は、受け取った録音をクラウドストレージに置くまでです
- 会議の録音は、参加者の合意を取ってから行う運用です

## ハードウェア

- M5Stack CoreS3 Lite（ESP32-S3、Flash 16MB / PSRAM 8MB）
  - ES7210 + デュアルマイク、AW88298 スピーカー（操作音用）
  - microSD スロット（LCD と SPI バスを共有）
  - 2.0インチ静電容量タッチ画面（320×240）、RTC（BM8563）、バッテリー 200mAh
- microSD 16GB（FAT32）

ハードウェアの改造やはんだ付けはしません。

## 構成

### ファームウェア（`firmware/`）

ESP-IDF v5.5 + R2P2-ESP32（PicoRuby）+ M5Unified の3層で構成します。基本方針は「秒単位の判断は Ruby、ミリ秒単位の処理は C/C++」です。

| 層 | 担当 |
|---|---|
| Ruby アプリ | 状態遷移、3画面の UI、MARK、メタデータ JSON、転送キュー、設定、WiFi 接続・NTP |
| 自作 mrbgem（C/C++） | `picoruby-m5`（Display / Touch / Power / Rtc / Speaker）<br>`picoruby-recorder`（録音タスク → PSRAM リングバッファ → SD 書込タスク）<br>`picoruby-uploader`（SD から読みながらチャンク分割で HTTPS PUT） |
| 基盤 | M5Unified / M5GFX、ESP-IDF（FreeRTOS、FATFS、esp_http_client、mbedtls） |

### API（`api/`）

デバイスからチャンク単位で受け取った録音を、クラウドストレージのチャンク追記 API にそのまま流します。言語は Go を想定しています（未確定）。

### skills（`skills/`）

AI Agent にコピーして渡す skills のテンプレートです。文字起こし（faster-whisper 想定、MARK を章区切りに反映）と、議事録の作成（要約・決定事項・ToDo・MARK 箇所の抜粋）を担います。

## 録音データの形式

- `REC_YYYYMMDD_HHMMSS.wav`: 16kHz / 16bit / モノラルの WAV（約115MB/時間）
- `REC_YYYYMMDD_HHMMSS.json`: 開始日時、MARK 時刻の列、モード

詳細なスキーマとアップロード仕様は `docs/protocol.md` に定義します（未作成）。

## ディレクトリ構成（予定）

```
firmware/   R2P2-ESP32、自作 mrbgem、Ruby アプリ
api/        録音を受け取りクラウドストレージへ流す API
skills/     AI Agent 用 skills のテンプレート
tools/      音質解析など検証用スクリプト
scripts/    ビルドなど開発作業用のスクリプト
docs/       protocol.md、journal/（開発ログ）
```

## 開発フェーズ

| フェーズ | 内容 |
|---|---|
| Phase 0 | 録音の基礎検証（録音・音質・microSD・バッテリーでの連続録音時間の実測） |
| Phase 1 | タッチ UI（3画面）・状態遷移・MARK・メタデータ。単体の録音デバイスとして完成 |
| Phase 2 | WiFi 自動アップロード + API + 議事録化 skills まで一気通貫 |
| Phase 3（任意） | BLE HID、USB MSC 転送、Opus 化、省電力の詰め |

## 開発手順

macOS（Apple Silicon）で確認した手順です。macOS の Docker は USB シリアルをコンテナに渡せないため、ESP-IDF はネイティブで導入します。

### 必要なもの

- [mise](https://mise.jdx.dev/)
- Homebrew
- Xcode Command Line Tools（`xcode-select --install`）

### ESP-IDF の導入

ホスト側のツール（Python、cmake、ccache、EIM）は `mise.toml` で、mise で入らない dfu-util は `Brewfile` で管理しています。ESP-IDF v5.5.4 は ESP-IDF Installation Manager（EIM）が `~/.espressif` に入れます。設定は `eim_config.toml` にあります。

```bash
mise trust && mise install
mise run idf:install
```

初回は15分ほどかかります。ESP-IDF を使うシェルで、毎回次を読み込みます。

```bash
source ~/.espressif/tools/activate_idf_v5.5.4.sh
idf.py --version   # ESP-IDF v5.5.4
```

### CoreS3 との接続

USB-C で接続すると `/dev/cu.usbmodemXXXX` が現れます。ESP32-S3 内蔵の USB-Serial/JTAG なので、ドライバは不要です。現れない場合は、データ通信に対応したケーブルか確認してください。

### 動作確認（hello_world）

```bash
mkdir -p ~/esp
cp -R $IDF_PATH/examples/get-started/hello_world ~/esp/hello_world
cd ~/esp/hello_world
idf.py set-target esp32s3
idf.py build
idf.py -p /dev/cu.usbmodemXXXX flash monitor
```

シリアルに `Hello world!` とチップ情報が出れば成功です。モニタは `Ctrl-]` で終了します。hello_world は LCD には何も表示しません。

導入時の詰まりどころは [docs/journal/2026-11-28-esp-idf-setup.md](docs/journal/2026-11-28-esp-idf-setup.md) にまとめています。

### ファームウェアのビルドと書き込み

`firmware/`（R2P2-ESP32）を CoreS3 向けにビルドして書き込みます。ESP-IDF の有効化などの環境の準備はタスクの中で行うので、activate スクリプトを読み込む必要はありません。

```bash
git submodule update --init --recursive   # 初回のみ
mise run fw:run
```

`fw:run` はビルド、書き込み、シリアルモニタを順に実行します。モニタは `Ctrl-]` で終了します。初回はセットアップ（ホスト側の mruby のビルドと `idf.py set-target esp32s3`）も行うため、数分かかります。

| タスク | 内容 |
|---|---|
| `mise run fw:run` | ビルド → 書き込み → シリアルモニタ |
| `mise run fw:build` | ビルドだけ行う |
| `mise run fw:flash` | ビルド済みのファームウェアを書き込む |
| `mise run fw:monitor` | シリアルモニタを開く |
| `mise run fw:setup` | セットアップからやり直す（sdkconfig も作り直す） |

- シリアルポートは自動で検出します。複数つながっているときは `PORT=/dev/cu.usbmodemXXXX mise run fw:run` で指定します
- 2回目以降の書き込みは、アプリ以外が前回と同じならアプリだけを書き込みます。storage（`/home` など）も初期化したいときは `FULL_FLASH=1` を付けます
- CoreS3 向けの sdkconfig は `SDKCONFIG_DEFAULTS` で組み合わせています（`scripts/firmware-env.sh`）。fragment を変えると、次のビルドで自動的にセットアップからやり直します。セットアップをやり直した後の最初の書き込みは全領域になり、storage（`/home` など）も初期化されるので、Ruby アプリは転送し直してください

設定の内容と判断理由は [docs/journal/2026-11-28-cores3-build.md](docs/journal/2026-11-28-cores3-build.md) にまとめています。

### Ruby アプリの転送と実行

Ruby アプリは `firmware/app/` に置き、シリアル経由でデバイスの `/home` に転送します。転送の前に、`mise run fw:build` を一度実行しておいてください（転送に使うホスト側の `picoruby` がビルドされます）。`Host picoruby not found. Run rake setup_<target> first` と出たときも、`mise run fw:build` を実行します。

```bash
mise run fw:put firmware/app/hello.rb             # /home/hello.rb に転送する
mise run fw:put firmware/app/hello.rb /home/a.rb  # 転送先を指定する
```

- デバイスのシェルがプロンプト（`$>`）で待っている状態で実行します。`irb` やアプリの実行中は転送できず、`no ACK from the shell` で失敗します
- `mise run fw:monitor` を開いたままでも、同じエラーで失敗します。モニタを `Ctrl-]` で閉じてから実行します
- シリアルポートは `fw:flash` と同じく自動で検出します。`PORT` で指定もできます
- `/home` のファイルは、アプリだけの書き込みなら残ります。全領域の書き込み（`FULL_FLASH=1` や、セットアップをやり直した後の最初の書き込み）をすると消えるので、転送し直してください

転送したら、`mise run fw:monitor` でシェルに入って実行します。

```text
$> ./hello.rb
Hello from quick-quotes-quill!
count: 1
count: 2
count: 3
$>
```

`/home/app.rb` は、起動時に自動で読み込まれます（`/etc/init.d/r2p2`）。

転送方法を調べた内容は [docs/journal/2026-11-29-ruby-file-transfer.md](docs/journal/2026-11-29-ruby-file-transfer.md) にまとめています。

### 音質解析（ステレオ WAV）

デュアルマイクの L / R / ミックスを数値で比べるときは、`tools/analyze_wav.py` を使います（追加依存なし）。

```bash
python3 tools/analyze_wav.py path/to/stereo.wav
mise run tools:analyze-wav -- path/to/stereo.wav
python3 tools/analyze_wav.py --self-test
```

定義と選定理由は [docs/journal/2026-12-02-wav-analyze.md](docs/journal/2026-12-02-wav-analyze.md) にあります。

## 開発ログ

試行錯誤の記録と実測値は `docs/journal/` に残します。
