# AtomS3R-CAM じゃんけん画像分類エッジAI

[English README](README.md)

M5Stack AtomS3R-CAM単体で、クラウドもPCも使わずに
グー・チョキ・パー・背景を認識し、手ごとに違う音で反応する
小さなエッジAIです。

- グー → 440Hz、チョキ → 660Hz、パー → 880Hz
- ESP32-S3 + GC0308カメラ + ES8311音声ベースで動作
- Edge Impulseで学習（MobileNetV2、96x96グレースケール、int8量子化）
- 2回目のデータ収集後の検証精度は95.8%

![小さな三脚に載ったAtomS3R-CAMと、向かい合う開いた手（パー）](docs/images/01-device-paper.jpg)

*開いた手と向かい合う実機。パーには880Hzの音が返ります。*

これは長いプロジェクトの第一歩です。少しずつ発展・高度化して、
いずれ起業の柱にしていきたいと考えています。日本だけでなく
世界の人に作業を知ってもらえるよう、過程を公開しながら進めます。

## 仕組み

1. カメラでQVGA画像を撮影する
2. 中央を切り取って96x96グレースケールに変換する
3. 量子化MobileNetV2で `background / paper / rock / scissors` に分類する
4. 音が鳴るのは、1つの手が確率50%以上かつ2位より30ポイント以上高く、
   それが3回連続したときだけ。条件を外れた推論が2回続くと
   リセットされ、同じ手を出し直すと再び鳴る

推論1回に約1.5秒かかるので、手は5秒ほど出し続けてください。
たまにグーとチョキを間違えます。それが第一歩の現在地です。

![シリアルモニタ: paperの確率が0.95を超えて音が鳴る](docs/images/02-serial-monitor-paper.png)

*paperが3回連続で勝ち、音が鳴った瞬間のシリアル出力:
`sound: paper -> 880 Hz (p=0.96, margin=0.96)`。*

## リポジトリ構成

- `firmware/rps-edge-ai-sound/` — 本体（推論＋音）
- `firmware/capture/` — データ収集用の撮影ファームウェア
- `firmware/sound-test/` — 音だけの単体テスト
- `tools/collect.ps1` — ラベルごとにJPEGを保存するPowerShellスクリプト
- `docs/development-log.md` — 開発の経緯と、はまったところの記録

dataset画像と、生成されたEdge Impulse Arduino libraryはまだ含まれていません。
本体をビルドするには、自分のEdge Impulseプロジェクトから
Arduino library（Quantized int8）を書き出し、
`firmware/rps-edge-ai-sound/lib/` の直下に置いてください。
`src/` と `library.properties` が見える階層が正しく、
一段深く置くとPlatformIOが読めません。

## ビルドと書き込み

本体（推論＋音）は `firmware/rps-edge-ai-sound/` から:

```powershell
pio run -t upload
pio device monitor
```

書き込み前にシリアルモニタを閉じ、リセットを約2秒長押し
（緑LEDが点いたら離す）してください。書き込み後はモニタを開いて
リセットを短押しし、USBの再接続を待ちます。各手順が必要な理由は
下の「はまったところ」に書いてあります。

自分のdatasetを集める場合は `firmware/capture/` を同じ手順で
書き込みます。Wi-Fiアクセスポイント `AtomS3R-CAM` が立ち上がるので、
使う前に `src/main.cpp` のパスワード（`change-me-please`）を
変更してください。PCをそのアクセスポイントに接続し、ブラウザの
ストリームタブを閉じてから、ラベル付き画像を保存します:

```powershell
powershell -ExecutionPolicy Bypass -File .\tools\collect.ps1 -Label rock -Count 30
```

## ハードウェア

- M5Stack AtomS3R-CAM AI Chatbotキット（M5STACK-K147-CAM）
  - ESP32-S3-PICO-1-N8R8、Flash 8MB、PSRAM 8MB
  - GC0308カメラ（0.3MP）
  - 音声ベース: ES8311、MEMSマイク、NS4150B、1Wスピーカー
- データ通信できるUSBケーブル（充電専用は認識されません）
- Windows PC + VS Code + PlatformIO

本体に色を変えるRGB LEDは確認できなかったため、反応は音で行います。

## 学習データとモデル

画像はすべてボード自身で、約20cmの距離から撮影しました。
学習条件と実使用条件をそろえるためです。

| クラス | 枚数 |
|--------|------|
| background | 50 |
| paper | 40 |
| rock | 30 |
| scissors | 30 |

Edge Impulse設定: Image classification、96x96、Fit shortest axis、
Grayscale、MobileNetV2 96x96 0.35の転移学習、20 cycles、
learning rate 0.0005、Data augmentation有効、最終層16 neurons、
dropout 0.1、train/test 80/20。

2回目の結果: 精度95.8%、Loss 0.21。検証ではbackground・rock・
scissorsが100%、paperが88.9%で、残りはrock判定でした。

![Edge Impulse Feature explorer: backgroundとpaperの重なり](docs/images/03-edge-impulse-feature-explorer.png)

*追加撮影後のFeature explorer。重なっているところが、まさに直したい境界です。*

![Edge Impulse学習結果: 精度95.8%と混同行列](docs/images/04-edge-impulse-training-result.png)

*2回目の学習結果。background・rock・scissorsは100%、paperは88.9%。*

## 開発のプロセス

1. **まず環境構築。** Windows + PlatformIO、heartbeat表示、
   カメラ映像で画角確認。
2. **データは実機で集める。** ボードがAPモードでWebサーバーを立て、
   `/stream` と `/capture` を提供。`tools/collect.ps1` で保存。
3. **学習と組み込み。** Edge Impulse → Arduino library（int8）→
   PlatformIOプロジェクトの `lib/` へ手置き。
4. **音は単体で確かめる。** 推論に混ぜる前に、660Hzだけを鳴らす
   テストで音声経路を証明した。
5. **推論と音を合流**し、実使用の感覚から発火条件を調整した。
6. **マウス誤判定を直す。** 机のマウスがグー判定になった。
   閾値を上げるのではなく、backgroundにマウス・丸い物・明るさの違う
   空の机・手の一部を追加撮影し、paperも増やして再学習した。

## はまったところ（読む人の助けになれば）

- **自室Wi-Fiの不安定さでtoolchainダウンロードが繰り返し切れた**
  （`IncompleteRead`）。速度測定は問題なくても、ルータから遠く
  ドアを何枚も挟むと不安定になる。PCをルータ側へ移して解決。
  長時間作業ではWindowsスリープをNeverに。
- **ウイルス対策ソフトは除外設定だけでは不十分だった。**
  私の環境では完全ディスエーブルが必要で、終わったら保護を戻した。
- **充電専用USBケーブルではボードが認識されない。** データ通信用を使う。
- **シリアルモニタを開いたままだとCOMポート占有で書き込めない。**
  書き込み前にCtrl+Cで閉じる。
- **書き込み前にはリセット長押しが必要**（約2秒、緑LEDで離す）。
  長押しなしで試して、やはり必要だと実機で確定した。
- **書き込み後はモニタを開いてリセット短押し**し、USB再接続を待つ。
  ESP32-S3のネイティブUSBは再起動で消えて現れるので、
  起動直後の出力は取り逃がしやすく、モニタが無言でも
  コードが死んでいるとは限らない。
- **撮影中はブラウザのストリームタブを閉じる。**
  接続を占有してcaptureスクリプトがタイムアウトする。
- **通常のPowerShellでは `pio` がPATHに入っていないことがある。**
  VS Codeのターミナルを使うか、プロファイルにPATHを追加する。
- **`pio run -t upload` はビルドも含む。** `pio run` 単体は、
  ビルドの失敗か書き込みの失敗かを切り分けたいときだけでよい。
- **検証精度100%は警告サインのことがある。** 最初のモデルは
  検証画像が学習と同条件に近くて100%だった。条件を広げた後の
  95.8%の方が信頼できる数字。
- **閾値はデータの代わりにならない。** 最初の発火条件
  （確率80%以上＋安定したbackgroundでリセット）は実使用で
  「壊れている」ように感じた。相対条件（50%以上＋差30ポイント、
  3回連続）の方が、確信のある判定の実態に合っていた。
- **volume・amplitude・gainは別の概念。** Amplitudeは音データの
  波の大きさ（int16で最大32767）、gainは倍率、volume設定は
  たいていgainの調整で、耳に届く大きさが結果。最初は音量50・
  振幅8000で小さな「プチ」だけ、音量100・振幅24000ではっきり
  聞こえた。合流版は音量80・振幅16000。振幅は割れない範囲で
  固定し、普段は音量で調整する。波の頭が上限で潰れると
  クリッピングで音が濁る。
- **libraryの置き場所の深さが大事。** Edge Impulse libraryは
  `lib/` 直下に `src/` が見える形で置く。
- **使わないフレームワークを引っ張らない。** 初期テンプレートの
  未使用M5Unified依存が大きなGitクローンを起こした。
  音テストに必要なのは `m5stack/M5Atomic-EchoBase@1.0.2` だけ。

## AIの利用について

このプロジェクトは、MetaのパーソナルAIエージェント **Muse** を
ペアプログラミングの相手として開発しました。手順の計画、
コードの下書き、シリアルログからの切り分け、ドキュメント作成を
一緒に進めています。実機の観察、判断、最終確認は私自身が行い、
ボードの実際の挙動が想定と違ったときは、実機で確かめた事実を
優先しました。

今後いくつかのフレームワークを試していく中で、Museでない
AIを使うこともあると思います。そのときは使ったものを記録します。
どう作ったかも、記録の一部だと考えているからです。

## これから

- rockとscissorsの分離を、条件の幅を広げたデータで改善する
- 推論の速度と安定性を上げる
- 英語のデモ動画と、過程の公開を続ける
- 小さくてプライベートなオンデバイス認識が、誰の役に立つかを探る

## ライセンス

[Apache License 2.0](LICENSE) で公開します。
dataset画像とEdge ImpulseのArduino libraryはこのリポジトリに含まれて
いないため、ライセンスの対象はここにあるコードとドキュメントです。

## 作者

[@xmarx-dev](https://github.com/xmarx-dev)
