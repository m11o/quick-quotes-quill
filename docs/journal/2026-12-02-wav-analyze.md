# 音質解析スクリプト（DEV-163）

日付: 2026-12-02

## 結論

- `tools/analyze_wav.py` で、16-bit ステレオ WAV の L / R / ミックスを数値比較できる
- 言語は Python 3（stdlib のみ。`wave` + `struct` + `math`）。`mise.toml` がすでに Python を管理しており、追加依存を増やさずに済む
- 用途は Phase 0 のモノラル化・ゲイン決定（DEV-164）向けのホスト検証ツール。文字起こし・要約パイプラインや本番 recorder / api には載せない。方針決定後も、再検証や手元チェック以外では使わない想定
- 言語は実装後に確認し、Python のままでよいと決めた（firmware の Ruby・将来 api の Go とは揃えない）
- 指標は RMS、ノイズフロア、クリップ率。ノイズフロアは 20 ms フレーム RMS の 10 パーセンタイル

## 使い方

```bash
python3 tools/analyze_wav.py path/to/stereo.wav
python3 tools/analyze_wav.py --self-test
```

`mise run tools:analyze-wav -- path/to/stereo.wav` でも同じ。

## 指標の定義

| 指標 | 定義 |
|---|---|
| RMS | 全サンプルの二乗平均平方根（振幅、フルスケールは 32767） |
| rms_dBFS | `20 * log10(RMS / 32767)` |
| noise（ノイズフロア） | 20 ms ごとのフレーム RMS を並べ、低い方から 10 パーセンタイル |
| clip_rate | `\|sample\| >= 32767` の割合 |
| mix | 各サンプルの `(L + R) / 2`（浮動小数で計算） |

モノラル化の方針決め（DEV-164）では、この出力と聴感を突き合わせる。

## 検証

```bash
python3 tools/analyze_wav.py --self-test
```

L を大きく・R を小さく・L にクリップ 1 サンプル入れた probe WAV で、`L RMS > mix RMS > R RMS` と L のクリップ検出を確認した。
