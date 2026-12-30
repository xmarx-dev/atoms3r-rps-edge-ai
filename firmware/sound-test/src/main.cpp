// Sound-only test for AtomS3R-CAM + Atomic Echo/Voice Base (ES8311).
// No camera, no inference. Plays one short 660 Hz tone at boot.
// Send 'b' from the serial monitor to play it again.
//
// API checked against m5stack/M5Atomic-EchoBase v1.0.2 (M5EchoBase.h)
// and the official RecordPlay example (AtomS3 pinmap, 16000 Hz).
// The library configures I2S as 16-bit stereo, so the buffer below is
// interleaved int16 left/right samples with the same value in both.

#include <Arduino.h>
#include <M5EchoBase.h>
#include <math.h>

static const int kSampleRate = 16000;
static const int kToneHz = 660;
static const int kToneMs = 300;
static const int kTailSilenceMs = 100;  // let the DMA drain before muting
static const int kFadeMs = 10;          // avoid click noise at both ends
static const int16_t kAmplitude = 24000; // of 32767; volume is set to 100%

static const int kToneFrames = kSampleRate * kToneMs / 1000;
static const int kTotalFrames =
    kSampleRate * (kToneMs + kTailSilenceMs) / 1000;
static int16_t toneBuffer[kTotalFrames * 2];  // stereo interleaved

#if defined(ESP_IDF_VERSION) && (ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0))
static M5EchoBase echobase;
#else
static M5EchoBase echobase(I2S_NUM_0);
#endif

static bool soundReady = false;

static void buildTone() {
  const int fadeFrames = kSampleRate * kFadeMs / 1000;
  for (int i = 0; i < kTotalFrames; i++) {
    int16_t sample = 0;
    if (i < kToneFrames) {
      double phase = 2.0 * PI * kToneHz * i / kSampleRate;
      double envelope = 1.0;
      if (i < fadeFrames) {
        envelope = (double)i / fadeFrames;
      } else if (i >= kToneFrames - fadeFrames) {
        envelope = (double)(kToneFrames - i) / fadeFrames;
      }
      sample = (int16_t)(kAmplitude * envelope * sin(phase));
    }
    toneBuffer[i * 2] = sample;      // left
    toneBuffer[i * 2 + 1] = sample;  // right
  }
}

static void playTone() {
  Serial.println("sound-test: playing 660 Hz tone...");
  echobase.setMute(false);
  delay(10);
  // clear_dma_buffer=false: the trailing silence in the buffer lets the
  // tone finish instead of being cut off when the DMA buffer is zeroed.
  bool ok = echobase.play((const uint8_t *)toneBuffer,
                          (int)sizeof(toneBuffer), false);
  delay(100);
  echobase.setMute(true);
  Serial.println(ok ? "sound-test: play OK. Send 'b' to play again."
                    : "sound-test: play FAILED");
}

void setup() {
  Serial.begin(115200);
  // Native USB CDC disconnects and re-enumerates on reboot; give the
  // monitor time to reconnect so the first lines are not lost.
  delay(2500);
  Serial.println("sound-test: start (no camera, no inference)");

  // AtomS3 pinmap: SDA=38, SCL=39, DIN=7, WS=6, DOUT=5, BCK=8.
  soundReady = echobase.init(kSampleRate, 38, 39, 7, 6, 5, 8, Wire);
  if (!soundReady) {
    Serial.println("sound-test: init FAILED");
    return;
  }
  Serial.println("sound-test: init OK");

  echobase.setSpeakerVolume(100);
  buildTone();
  playTone();
}

void loop() {
  if (!soundReady) {
    Serial.println("sound-test: init FAILED (check base connection)");
    delay(2000);
    return;
  }
  if (Serial.available() > 0) {
    char c = (char)Serial.read();
    if (c == 'b' || c == 'B') {
      playTone();
    } else if (c != '\r' && c != '\n') {
      Serial.print("sound-test: received '");
      Serial.print(c);
      Serial.println("' (send 'b' to play)");
    }
  }
  // Heartbeat so a silent monitor can be told apart from a dead board.
  static unsigned long lastHeartbeat = 0;
  if (millis() - lastHeartbeat >= 5000) {
    lastHeartbeat = millis();
    Serial.println("sound-test: ready. Send 'b' to play.");
  }
  delay(10);
}
