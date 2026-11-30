# Ruby ファイルの転送と hello.rb の実行（DEV-146）

日付: 2026-11-29

## 結論

- Ruby ファイルは、upstream にある `rake picomodem:put` で R2P2 シェルに転送する。PicoModem（RBTP）というプロトコルで、R2P2 Web Terminal のファイルアップロードと同じもの
- macOS では、upstream のタスクのままだと毎回 `PORT` を指定する必要がある。そこで `mise run fw:put` を足し、`fw:flash` と同じ方法でポートを自動検出するようにした
- Ruby アプリは `firmware/app/` に置き、デバイスの `/home` に転送する。`firmware/app/hello.rb` を転送し、シェルで実行すると出力がシリアルに出た

## 調べたこと

R2P2 のシェルにファイルを入れる方法は次の3つ。

| 方法 | 中身 | 判断 |
|---|---|---|
| A. `rake picomodem:put`（採用） | シリアル経由で1ファイルずつ転送する。ホスト側のクライアントは picoruby の `mrbgems/picoruby-picomodem/tools/picomodem.rb` で、`rake setup_*` がビルドするホスト向けの `picoruby` で動く。ファイルの中身は CRC-32 で両端照合する | 書き込みのやり直しなしで、アプリのファイルだけを差し替えられる |
| B. `firmware/storage/home/` に置いて書き込む | storage イメージ（LittleFS）に入れて、`FULL_FLASH=1` で全領域を書き込む | ファイルを1つ変えるたびに全領域の書き込みになる。storage の他のファイルも初期化される |
| C. R2P2 Web Terminal の File Editor | ブラウザ（Web Serial）から転送する | 手作業なので、リポジトリのファイルと同期しにくい |

ファイルを書き換えるたびに試す使い方になるので A にした。

### PicoModem の動き

- クライアントが Ctrl-B を送ると、シェルが転送モードに入る。プロンプト（`$>`）で待っているときしか反応しない
- `irb` やアプリの実行中、または別のプロセス（`rake monitor` など）が同じシリアルポートを開いているときは、クライアントが `picomodem: no ACK from the shell (is it at the prompt?)` を出して終了する。どちらも実機で確かめた。失敗まで約7秒かかる
- クライアントは、ポートを指定しないと `/dev/ttyACM0` を使う（Linux のデバイス名）。upstream の `picomodem.rake` は `PORT` をそのまま渡すだけで、`rake flash` / `rake monitor` のような自動検出はしない

## `fw:put`

```bash
mise run fw:put firmware/app/hello.rb             # /home/hello.rb に転送する
mise run fw:put firmware/app/hello.rb /home/a.rb  # 転送先を指定する
```

- ポートは `EspFlash::SerialPort.resolve`（`rake flash` が使うもの）で決める。`PORT` があればそれを使う。候補が1つならそれを使い、複数あれば選ばせる
- 転送先の既定は `/home/<ファイル名>`。upstream のクライアントの既定はファイル名だけ（相対パス）だが、どこに入るかを明示した
- `LOCAL` は、mise を実行したディレクトリからの相対パスで受け取る（タスクの `dir = "{{cwd}}"`）。`firmware-env.sh` が `firmware/` に移動するので、その前に絶対パスに直している
- パスは rake の引数（`picomodem:put[LOCAL,REMOTE]`）に埋め込むので、カンマは区切りに、バックスラッシュはエスケープとして解釈される。たとえば `my,file.rb` は、LOCAL が `my`、REMOTE が `file.rb` として扱われ、エラーにならないまま別の転送になる。そのため、どちらかを含むパスはエラーにした
- ホスト側の `picoruby` がないと、upstream の `Host picoruby not found. Run rake setup_<target> first` で失敗する。このリポジトリでは `mise run fw:build` で用意する。`fw:put` から `ensure_setup` は呼ばない（転送のついでに build/ を作り直すと、次の書き込みが全領域になってしまうため）
- upstream のファイルは改変せず、`mise.toml` と `scripts/firmware-env.sh` への追加だけで済ませた

## 実行方法

`mise run fw:monitor` でシェルに入り、`./hello.rb` を打つ。`/home` は `HOME` でもあり、シェルはそこから始まる。

`/home/app.mrb` または `/home/app.rb` は、起動時に `/etc/init.d/r2p2` が自動で読み込む（`app.mrb` が優先）。常駐させる Ruby アプリは、この仕組みに乗せる想定。

## 実機確認

CoreS3 Lite を USB-C で直結して確認した。

1. この worktree で `mise run fw:build`（初回なのでセットアップ込み）→ `mise run fw:flash`。セットアップ後の最初の書き込みなので全領域になった
2. `mise run fw:put firmware/app/hello.rb`

   ```
   put .../firmware/app/hello.rb -> /home/hello.rb (82 bytes, crc32 0xc27cd370)
   [PicoModem] write /home/hello.rb
   ```

3. シェルで実行した

   ```
   $> ./hello.rb
   Hello from quick-quotes-quill!
   count: 1
   count: 2
   count: 3
   $>
   ```

ほかに確かめたこと:

- `firmware/app/` に移動して `mise run fw:put hello.rb /home/hello2.rb` を実行すると、そのディレクトリからの相対パスとして転送された
- スペースを含むディレクトリのファイルも転送できた
- カンマを含む LOCAL と、バックスラッシュを含む REMOTE は、転送前にエラーになった
- 存在しないファイルを指定すると、`realpath: nope.rb: No such file or directory` でタスクが失敗した
- `irb` の実行中と、別のプロセスがポートを開いている間は、上記の `no ACK` で失敗した

## 未確認

- 数十KB規模のファイルの転送時間。Ruby アプリが大きくなったら測る
- `firmware/app/` 以下をまとめて転送する手段。いまは1ファイルずつなので、ファイルが増えたら考える
