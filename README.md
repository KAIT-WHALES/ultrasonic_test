# 超音波センサ 距離測定テスト (SPIKE Prime / spike-rt)

SPIKE Prime の超音波センサで距離を測り、その値を Bluetooth でブラウザに送り続けるプログラムです。
フォースセンサーを押すたびに、2 つの読み方 (TRAW / DIST) を切り替えられます。

| 項目 | 内容 |
| --- | --- |
| `DISTL` | 標準 API (`pup_ultrasonic_sensor_distance`) で得た距離 [mm]。エコーが弱いと -1 になる |
| `TRAW` | pbio から直接読んだ生の往復エコー時間 [us] と、それを音速 343 m/s で換算した距離 [mm] |

## 準備

- 超音波センサをハブの **ポート F** に接続する
  (別のポートを使うときは `app.c` の `sonic_sensor_port` を変更)
- フォースセンサーをハブの **ポート D** に接続する
  (別のポートを使うときは `app.c` の `force_sensor_port` を変更)
- spike-rt の開発環境 (`sdk/workspace`) が使えること

## ビルドと書き込み

1. このディレクトリを spike-rt の `sdk/workspace` 以下に置く
2. spike-rt の手順どおりにビルドして `asp.bin` を作り、ハブに書き込む

Bluetooth の接続名はデフォルトで「Pybricks Hub」です。
変更したい場合は `sdk/workspace/HUB_NAME` というファイルを作り、半角英数字・記号 15 文字以内で新しい名前を書いておくと、`asp.bin` の作成時に取り込まれます。

## 使い方

1. Google Chrome で <https://code.pybricks.com> を開く
2. Bluetooth ボタンを押して SPIKE Prime ハブと接続する
3. 接続すると、画面下のターミナルに測定値が流れ続ける
4. フォースセンサーを押すと、TRAW と DIST が切り替わる
   (起動直後は TRAW。押すたびにビープが鳴り、ハブのディスプレイに今のモード `T` / `D` が出る)

出力例:

```
TRAW=1458us(250mm)
TRAW=32767us(-1mm)
--- MODE: DIST ---
DISTL=250mm
DISTL=-1mm
```

TRAW が 30000us を超える場合(測定範囲外・エコーなし)は、換算距離を -1mm と表示します。

接続に失敗するとビープ音が鳴り、ディスプレイに「PAIRING FAILED」または「INVALID PORTID」と表示された後、5 秒でハブの電源が切れます。

## 注意

超音波センサーのモード切替には約 50ms かかりますが、フォースセンサーで切り替えたときだけ発生し、
同じモードで読んでいる間は掛かりません。

## ファイル構成

| ファイル | 内容 |
| --- | --- |
| `app.c` | メイン処理 (測定・フォースセンサーでのモード切替・Bluetooth 送信) |
| `app.h` | タスク優先度・スタックサイズの定義 |
| `app.cfg` | カーネル設定 (メインタスクの生成) |
| `app.cdl` | TECS コンポーネント記述 (シリアルポートなど) |
| `Makefile.inc` | ビルド設定 |
