# NS-1用 自作メーター（ns1-diy-meter）

> **English:** A DIY digital dash for the Honda NS-1 (50 cc two-stroke): an ESP32-S3 driving a 5-inch 800×480 TFT through its FT813 graphics chip, operated from a phone. **So far it only runs in a PC/browser simulator. The real display and ESP32-S3 build are untested.** Warning: the screen and videos contain fast flashing. Documentation is in Japanese.

> ## ⚠️ 光の点滅に注意
> 12,000回転から上で、**1秒に約7.5回の速い点滅**が出ます。標準モードはタコメーターの部分、スポーツモードは**画面全体が赤と黒**で点滅します。シミュレーターと `demo/` の動画でも同じです。光の点滅で気分が悪くなる人や、光過敏性発作の心配がある人は見ないでください。

![標準モード](images/standard.png)

| スポーツモード | 11,500回転からオレンジ |
|---|---|
| ![スポーツモード](images/sport.png) | ![オレンジの表示](images/sport-orange.png) |

（どれも、実機と同じ描画の命令をPC上の代役で絵にしたものです。写真ではありません）

動画（点滅あり）: [デモ 約40秒](demo/ns1-meter-demo.mp4) ／ [オープニング](demo/ns1-meter-opening.mp4) ／ [オープニング、等速と半分の速さ](demo/ns1-meter-opening-slow.mp4)。走りは計算で作ったもので、実車の走行ではありません。動画はトリップA/Bを足す前の版なので、「TRIP」とだけ出ます。

## できること

- 回転数、速度、ギア段数、水温、電圧、オド、トリップA/B、時計
- 標準モード（大きい丸タコ）とスポーツモード（横長のタコと大きいギア）、数字一覧、CDIの情報
- トリップはAとBを別々に数える。本体には片方（「TRIP A」か「TRIP B」）、スマホには両方出る。**Aは給油までの距離と連動**していて、Aを0に戻すと残りの距離も満タンに戻る。途中の距離を測る時はBを使う
- 走行中はギア段数、停車中は給油までの距離の目安、平均速度、走行時間
- 0-100km/hの自動計測と記録
- ウインカー、ハイビーム、ニュートラル、オイル、給油、水温、電圧、点火系の異常のランプ
- 操作はスマホから（XIAO ESP32C3がBluetoothの橋渡し）。[自作CDI（ns1-diy-cdi）](https://github.com/teamkller1200/ns1-diy-cdi)の点火時期や異常も出せる
- カーブもメーターも操作できる共通のスマホ画面は、ns1-diy-cdiの[software/web/ns1-cdi.html](https://github.com/teamkller1200/ns1-diy-cdi/blob/main/software/web/ns1-cdi.html)にある。このリポジトリの[firmware/web/phone.html](firmware/web/phone.html)は、メーターの操作だけの画面

## ハンドルのボタン（付けなくても動く）

普通の押しボタンを1個、あとから足せます。ESP32-S3の**GPIO21とGND**につなぎ、押すとGNDにつながる形です。

| 操作 | 動き |
|---|---|
| 1回押す | 標準とスポーツの切り替え |
| 2回押す | 本体に出すトリップのA/B切り替え |
| 長押しして離す（1.5〜6秒、停止中だけ） | 出ているトリップを0に戻す。Aなら給油までの距離も満タンに戻る |

線をそのままつながず、保護回路を入れる前提です（12Vが触れるとボードが壊れます）。回路の案は [firmware/README.md](firmware/README.md) の「ハンドルのボタン」にありますが、計算だけで、実物では試していません。

## 今どこまで確認したか

| | 状態 |
|---|---|
| 計算、画面の配置、描画の命令 | PC上の自動テストとブラウザのシミュレーターで動作 |
| トリップA/B、給油との連動、ボタンの3操作 | PC上のテストだけ。**実物のボタンと保護回路は未確認** |
| ESP32-S3用のビルド（ESP-IDF） | **まだ一度も通していない** |
| 本物の液晶（FT813）での表示 | **未確認** |
| iPhone、Bluetooth、スマホからの本物の操作 | **未確認** |
| 車体の信号（タコ、車輪、水温、ランプ）、電源、保護回路、ケース、防水 | **未確認、または未設計** |

水温、電圧、気温を読む部分はまだ作っていません。レッドゾーンやしきい値は「仮」の値で、`firmware/core/config.h` にまとめてあります。

**純正のメーターの代わりにはなりません。** 純正の速度計と走行距離計を残す前提です。公道での使用や車検・保安基準への適合は保証しません。車体の12Vの線を、保護回路なしでマイコンにつながないでください。

作者個人の実験の記録です。Honda（本田技研工業）とは関係ありません。

## すぐ試す

このリポジトリをダウンロードして、[firmware/web/index.html](firmware/web/index.html) をブラウザで開きます。スライダーで回転数を変えたり、わざと信号を切ったりできます（点滅あり。文字のフォントだけGoogle Fontsから読み込みます）。

## まず見る所

| やりたいこと | 読む物 |
|---|---|
| プログラムの中身、ビルド、実機で最初に見る所 | [firmware/README.md](firmware/README.md) |
| 部品、つなぐ物、まだ決まっていない事 | [docs/部品と未確認の点.md](docs/部品と未確認の点.md) |
| 車輪の速度センサー | [docs/車輪センサーの作り方.md](docs/車輪センサーの作り方.md) |
| スマホ、XIAO、CDIとの通信 | [firmware/docs/メーターの通信.md](firmware/docs/メーターの通信.md) |

## ビルドと試験

Ubuntu 24.04で確認しています。

```sh
sudo apt install g++ clang lld
cd firmware
sh tools/test.sh          # 自動テスト。1分くらい
sh tools/build_wasm.sh    # シミュレーターの作り直し
```

文字の画像を作り直す時だけ、`fonts-crosextra-carlito` とPythonのPillowが要ります（`tools/gen_fonts.py`）。

ESP32-S3は `cd firmware/esp32s3 && idf.py set-target esp32s3 build` の想定ですが、未確認です。

## ライセンス

- プログラム（`firmware/`）: [MIT](LICENSE)
- 文書、画像、動画: [CC BY 4.0](LICENSES/CC-BY-4.0.txt)
- 文字の画像（`firmware/core/font_data.*` と、それを含む `firmware/web/gauge-wasm.js` の文字の部分）: [SIL OFL 1.1](LICENSES/OFL-1.1.txt)。くわしくは [THIRD_PARTY.md](THIRD_PARTY.md)

設計とプログラムの多くはAI（Claude）を使って作りました。間違いがある前提で、自分で確かめてから使ってください。
