# Development log / 開発ログ

## 2026-12-26 — Step one works / 第一歩が動いた

- Environment set up: Windows, VS Code (English UI), PlatformIO.
  The hardest part was not code but downloads dying on unstable
  room Wi-Fi, plus antivirus interference.
- Camera confirmed; a hand fills the frame at about 20 cm.
- Dataset v1 captured with the board itself:
  rock 30, scissors 30, background 30, paper 24.
- Edge Impulse training reached 100.0% validation accuracy, loss 0.09.
  In hindsight that number was optimistic: validation conditions
  were too close to training conditions.
- On-device inference worked. Position mattered: scissors first
  looked like rock until the hand was placed where training put it.
- A computer mouse on the desk was classified as rock.
  Recorded as the first real bug to fix with data, not thresholds.

環境構築、カメラ確認、データ収集、学習、実機推論まで到達。
検証100%は楽観的で、マウスがグー判定になる誤判定を確認した。

## 2026-12-27 — Sound, then inference + sound / 音、そして合流

- Speaker-only test first, isolated from inference.
  Volume 50 / amplitude 8000 gave only a tiny click.
  Volume 100 / amplitude 24000 gave a clear 660 Hz tone.
  Lesson: amplitude, gain, and volume are different knobs.
- Merged inference and sound at volume 80 / amplitude 16000:
  rock 440 Hz, scissors 660 Hz, paper 880 Hz.
- First trigger (80% probability, stable background to re-arm)
  felt broken: after one tone, the same hand would not retrigger.
- Revised trigger: one hand at 50% or more and 30+ points ahead
  of the runner-up, 3 inferences in a row; re-arm after
  2 non-qualifying inferences. Verified on the device.
- Flashing procedure settled by experiment: close the monitor,
  long-press reset (about 2 s, green LED) before upload;
  after upload, open the monitor and short-press reset,
  then wait for USB reconnection.

音だけの単体テストを先にやり、推論と合流した。
発火条件は絶対確率ではなく相対的な差で決める形に改めた。
書き込み前は長押し、書き込み後はモニタを開いて短押し。

## 2026-12-29 — More background, retrain / 追加撮影と再学習

- Added background +20 (mouse, round objects, empty desk in
  different light, partial hands) for 50 total,
  and paper +16 for 40 total. Rock and scissors stayed at 30.
- Feature explorer showed background/paper overlap, which was
  expected: that boundary is exactly what the new data targets.
- Retrained with identical settings to keep the comparison clean:
  accuracy 95.8%, loss 0.21. Background, rock, scissors 100%;
  paper 88.9% with the rest predicted as rock.
- Swapped the library into the merged firmware, rebuilt, and
  checked on the device. Occasional rock/scissors confusion
  remains, acceptable for step one.
- Decided the direction from here: keep developing this in public,
  in English first, toward eventually founding a business on it.
  GitHub first, then English demo videos.

backgroundとpaperを追加撮影して再学習。精度95.8%は
条件を広げた分だけ正直な数字。ここから公開しながら育てる。
