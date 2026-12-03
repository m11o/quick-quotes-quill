# mise の fw:* タスクから source する。CoreS3 向けにファームウェアをビルドする環境を整え、firmware/ に移動する
# 各手順の理由は docs/journal/2026-11-28-r2p2-esp32-import.md の「つまずいた点」を参照

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
FIRMWARE_DIR="$REPO_ROOT/firmware"
IDF_ACTIVATE="$HOME/.espressif/tools/activate_idf_v5.5.4.sh"

if [ ! -f "$IDF_ACTIVATE" ]; then
  echo "ESP-IDF v5.5.4 が見つかりません。先に mise run idf:install を実行してください" >&2
  exit 1
fi

# esp-clang を PATH から外した値を返す
strip_esp_clang() {
  echo "$PATH" | tr ':' '\n' | grep -v esp-clang | paste -sd: -
}

# ESP-IDF を有効化すると esp-clang が clang として使われ、gem のネイティブ拡張がビルドできなくなるため、先に入れておく。
# 呼び出し元のシェルで ESP-IDF を有効化済みでも esp-clang が使われないよう、PATH から外して実行する
(PATH="$(strip_esp_clang)"; cd "$FIRMWARE_DIR/components/picoruby-esp32/picoruby" && { bundle check >/dev/null || bundle install; }) || exit 1

# shellcheck disable=SC1090
. "$IDF_ACTIVATE" >/dev/null || exit 1

set -eo pipefail

# ホスト向けの mrbc が esp-clang でビルドされないよう、esp-clang を PATH から外す（有効化で再び入るため）
PATH="$IDF_PATH/tools:$(strip_esp_clang)"
export PATH

# ホスト向けの mrbc がリンクする ssl / crypto
OPENSSL_PREFIX="$(brew --prefix openssl@3)"
export LIBRARY_PATH="$OPENSSL_PREFIX/lib" CPATH="$OPENSSL_PREFIX/include"

# CoreS3: USB-Serial/JTAG をコンソールにし、Quad PSRAM と Flash 16MB を使う
export SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfigs/usb_console;sdkconfigs/spiram_quad;sdkconfigs/cores3"

# picoruby_task のスタック。8KB だと M5.update + Display の Ruby ループで溢れる (DEV-149)
export PICORB_TASK_STACK_SIZE=16384

cd "$FIRMWARE_DIR"

# どの SDKCONFIG_DEFAULTS でセットアップしたかを残すファイル（build/ ごと消えればセットアップからやり直す）
SETUP_STAMP="build/.fw-sdkconfig-defaults"

# mise タスクでは `ensure_setup && rake ...` のように && の途中で呼ばれ、errexit が効かない。失敗は明示的に返す。
# 途中で失敗・中断してもセットアップ済みと扱われないよう、先にスタンプを消しておく
fw_setup() {
  rm -f "$SETUP_STAMP"
  rake setup_esp32s3 || return
  echo "$SDKCONFIG_DEFAULTS" > "$SETUP_STAMP"
  echo "セットアップで build/ を作り直したため、次の書き込みはアプリ以外も含む全領域になり、storage の /home などは初期化されます"
}

# sdkconfig は既存の値が優先され、SDKCONFIG_DEFAULTS や fragment を変えても反映されない。
# 変わっていればセットアップ（set-target で sdkconfig を作り直す）からやり直す
ensure_setup() {
  local fragment fragments
  if [ ! -f sdkconfig ] || [ "$(cat "$SETUP_STAMP" 2>/dev/null)" != "$SDKCONFIG_DEFAULTS" ]; then
    fw_setup
    return
  fi
  IFS=';' read -ra fragments <<< "$SDKCONFIG_DEFAULTS"
  for fragment in "${fragments[@]}"; do
    if [ "$fragment" -nt "$SETUP_STAMP" ]; then
      echo "$fragment が前回のセットアップ後に変更されたため、セットアップからやり直します"
      fw_setup
      return
    fi
  done
}

# fw:put から呼ぶ。ファイルをデバイスに転送する（転送先の既定は /home/<ファイル名>）。
# upstream の picomodem:put はポートの既定が /dev/ttyACM0 で macOS では使えないため、rake flash と同じ方法でポートを決めて渡す
fw_put() {
  local local_path="$1" remote="${2:-/home/$(basename "$1")}" port
  # rake の引数（task[a,b]）として渡すので、カンマは区切りに、バックスラッシュはエスケープとして解釈されてしまう
  case "$local_path$remote" in
    *,* | *\\*)
      echo "パスにカンマとバックスラッシュは使えません: $local_path -> $remote" >&2
      return 1
      ;;
  esac
  port="$(ruby -r ./lib/esp_flash -e 'begin; puts EspFlash::SerialPort.resolve(ENV["PORT"]); rescue EspFlash::Error => e; abort e.message; end')" || return
  PORT="$port" rake "picomodem:put[$local_path,$remote]"
}
