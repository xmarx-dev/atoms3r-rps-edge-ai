# AtomS3R-CAM Rock-Paper-Scissors Edge AI

[日本語版 README](README.ja.md)

A tiny edge-AI device that recognizes rock, scissors, paper, and background
entirely on an M5Stack AtomS3R-CAM — no cloud, no PC in the loop — and
answers each hand with a different tone from its speaker.

![AtomS3R-CAM on a small tripod facing an open hand (paper)](docs/images/01-device-paper.jpg)

*The device facing an open hand. Paper gets an 880 Hz tone.*

- Rock → 440 Hz, Scissors → 660 Hz, Paper → 880 Hz
- Runs on ESP32-S3 with a GC0308 camera and an ES8311 audio base
- Model trained with Edge Impulse (MobileNetV2, 96x96 grayscale, int8)
- Validation accuracy 95.8% after the second round of data collection

This is step one of a longer project. I plan to keep developing it,
make it more capable over time, and eventually grow it into the
foundation of a business. I am building in public so that people
anywhere in the world can follow along, learn from my mistakes,
and tell me what they think.

## How it works

1. The camera captures a QVGA frame.
2. The frame is center-cropped and resized to 96x96 grayscale.
3. A quantized MobileNetV2 model classifies it into
   `background / paper / rock / scissors`.
4. A tone plays only when one hand is clearly winning:
   probability at least 50%, at least 30 points ahead of the
   runner-up, for 3 inferences in a row. After 2 non-qualifying
   inferences the trigger re-arms, so showing the same hand again
   plays the tone again.

Inference takes about 1.5 s, so hold your hand still for roughly
5 seconds. It still occasionally confuses rock and scissors.
That is where step one honestly stands.

![Serial monitor: paper probability rises past 0.95 and the tone triggers](docs/images/02-serial-monitor-paper.png)

*Serial output as paper wins three inferences in a row:
`sound: paper -> 880 Hz (p=0.96, margin=0.96)`.*

## Repository layout

- `firmware/rps-edge-ai-sound/` — the main firmware (inference + sound)
- `firmware/capture/` — camera capture firmware used to collect the dataset
- `firmware/sound-test/` — speaker-only test used to isolate audio problems
- `tools/collect.ps1` — PowerShell script that saves captured JPEGs per label
- `docs/development-log.md` — how this was built, including the dead ends

The dataset images and the generated Edge Impulse Arduino library are
not included yet. To build the main firmware, export an Arduino library
(Quantized int8) from your own Edge Impulse project and place it under
`firmware/rps-edge-ai-sound/lib/` so that `src/` and
`library.properties` sit directly inside the library folder.
An extra nesting level makes PlatformIO unable to find it.

## Build and flash

Main firmware (inference + sound), from `firmware/rps-edge-ai-sound/`:

```powershell
pio run -t upload
pio device monitor
```

Close the serial monitor before uploading, long-press reset for about
2 seconds (release when the green LED lights) before flashing, and
after flashing open the monitor and short-press reset, then wait for
USB to reconnect. See the pitfalls below for why each step matters.

To collect your own dataset, flash `firmware/capture/` the same way.
It starts a Wi-Fi access point named `AtomS3R-CAM`; change the
password in `src/main.cpp` (`change-me-please`) before use.
Connect the PC to that access point, close any browser stream tab,
then save labeled images with:

```powershell
powershell -ExecutionPolicy Bypass -File .\tools\collect.ps1 -Label rock -Count 30
```

## Hardware

- M5Stack AtomS3R-CAM AI Chatbot kit (M5STACK-K147-CAM)
  - ESP32-S3-PICO-1-N8R8, 8 MB flash, 8 MB PSRAM
  - GC0308 camera (0.3 MP)
  - Audio base: ES8311 codec, MEMS microphone, NS4150B amp, 1 W speaker
- A USB cable that carries data (charge-only cables will not work)
- Windows PC with VS Code and PlatformIO

There is no color-changing RGB LED on this board that I could find,
which is why feedback is sound, not light.

## Training data and model

All images were captured with the board itself, at roughly 20 cm,
so training conditions match real use.

| class      | images |
|------------|--------|
| background | 50     |
| paper      | 40     |
| rock       | 30     |
| scissors   | 30     |

Edge Impulse settings: image classification, 96x96, fit shortest axis,
grayscale, transfer learning with MobileNetV2 96x96 0.35,
20 cycles, learning rate 0.0005, data augmentation on,
final layer 16 neurons, dropout 0.1, train/test split 80/20.

Second-round result: accuracy 95.8%, loss 0.21.
Background, rock, and scissors were 100% on the validation set;
paper was 88.9%, with the rest predicted as rock.

![Edge Impulse feature explorer: background and paper overlap, which is exactly the boundary the extra data targets](docs/images/03-edge-impulse-feature-explorer.png)

*Feature explorer after adding background and paper images. The overlap is the honest part.*

![Edge Impulse training result: 95.8% accuracy, confusion matrix](docs/images/04-edge-impulse-training-result.png)

*Second-round training result. Background, rock, and scissors at 100%; paper at 88.9%.*

## Development process

1. **Environment first.** PlatformIO on Windows, a blinking/heartbeat
   sketch, then camera streaming to confirm the field of view.
2. **Collect data with the device itself.** A small access-point web
   server on the board serves `/stream` and `/capture`;
   `tools/collect.ps1` saves labeled JPEGs on the PC.
3. **Train and deploy.** Edge Impulse → Arduino library (int8) →
   dropped into the PlatformIO project `lib/` folder.
4. **Sound on its own.** Before merging, a speaker-only test
   (`firmware/sound-test/`) proved the audio path with a 660 Hz tone.
5. **Merge inference and sound**, then tune the trigger condition
   from real use (see pitfalls below).
6. **Fix the mouse.** A computer mouse on the desk was classified as
   rock. Instead of raising thresholds, I collected more background
   images — mouse, round objects, empty desk in different light,
   partial hands — plus more paper images, and retrained.

## Pitfalls I hit (so you don't have to)

- **Unstable Wi-Fi broke toolchain downloads** with repeated
  `IncompleteRead` errors. Speed tests looked fine; the room was far
  from the router with several doors in between. Moving the PC closer
  fixed it. Also disable Windows sleep during long downloads.
- **Antivirus exclusions were not enough.** In my case the security
  software had to be fully disabled during setup, then turned back on.
- **Charge-only USB cables** make the board invisible. Use a data cable.
- **An open serial monitor blocks flashing** because it holds the COM
  port. Close it (Ctrl+C) before uploading.
- **This board needs a long reset press before flashing** — about
  2 seconds, release when the green LED lights. I verified that
  skipping it fails on my board.
- **After flashing, open the monitor and short-press reset**, then
  wait for USB to reconnect. The ESP32-S3 native USB serial port
  disappears and reappears on reset, so early output is easy to miss
  and a silent monitor does not always mean dead code.
- **Close the browser stream tab while capturing.** It holds the
  connection and makes the capture script time out.
- **`pio` may not be on your PATH** in a plain PowerShell.
  Use the VS Code terminal, or add PlatformIO to your PowerShell profile.
- **`pio run -t upload` already builds.** A separate `pio run` is only
  needed when you want to isolate a build failure from an upload failure.
- **A 100% validation score can be a warning sign.** My first model
  scored 100% because validation images were too similar to training
  images. After widening the data, 95.8% was the more honest number.
- **Thresholds are not a substitute for data.** The first trigger
  required 80% probability and a stable background to re-arm, which
  felt broken in real use. A relative condition (50% + 30-point
  margin, 3 in a row) matched how confident detections actually look.
- **Volume, amplitude, and gain are different things.** Amplitude is
  the size of the samples in your data (max 32767 for int16). Gain is
  a multiplier. A volume setting usually controls gain, and loudness
  is what your ear reports. My first tone was just a tiny click at
  volume 50 / amplitude 8000; volume 100 / amplitude 24000 was clear.
  The merged firmware uses volume 80 / amplitude 16000. Keep amplitude
  safely below the ceiling and adjust volume; clipping flattens the
  waveform and sounds harsh.
- **Library folder depth matters.** The Edge Impulse library must sit
  directly under `lib/` with `src/` visible, not nested one level deeper.
- **Don't pull in frameworks you don't use.** An early template dragged
  in M5Unified and a large git clone for nothing. The sound test needs
  only `m5stack/M5Atomic-EchoBase@1.0.2`.

## About AI assistance

This project was developed with **Muse**, Meta's personal AI agent,
as a pair-programming partner: planning the steps, drafting code,
debugging from serial logs, and writing documentation.
Hardware observations, decisions, and final verification were mine —
several times the board behaved differently from what either of us
expected, and what I confirmed on the real device won.

Going forward I intend to try several frameworks and tools, and that
may include AI assistants other than Muse. I will note what I used
as I go, because how the work was done is part of the record.

## Roadmap

- Improve rock/scissors separation with more varied data
- Faster, more stable inference
- English demo videos and build-in-public updates
- Explore who this kind of tiny, private, on-device recognition
  can actually help

## License

Licensed under the [Apache License 2.0](LICENSE).
The dataset images and the Edge Impulse Arduino library are not included in
this repository, so this license covers the code and documentation here.

## Author

[@xmarx-dev](https://github.com/xmarx-dev)
