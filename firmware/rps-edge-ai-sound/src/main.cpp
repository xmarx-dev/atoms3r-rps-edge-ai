#include <Arduino.h>
#include "esp_camera.h"
#include "img_converters.h"
// Edge Impulse Arduino library header (project: x-mar-x-project-1)
#include <x-mar-x-project-1_inferencing.h>
#include <M5EchoBase.h>
#include <math.h>
#include <string.h>

// AtomS3R-CAM (GC0308) pin map, per M5Stack official docs.
#define CAM_POWER_GPIO 18
#define XCLK_GPIO_NUM 21
#define SIOD_GPIO_NUM 12
#define SIOC_GPIO_NUM 9
#define Y9_GPIO_NUM 13
#define Y8_GPIO_NUM 11
#define Y7_GPIO_NUM 17
#define Y6_GPIO_NUM 4
#define Y5_GPIO_NUM 48
#define Y4_GPIO_NUM 46
#define Y3_GPIO_NUM 42
#define Y2_GPIO_NUM 3
#define VSYNC_GPIO_NUM 10
#define HREF_GPIO_NUM 14
#define PCLK_GPIO_NUM 40

static uint8_t *snapshot_buf = nullptr;  // 96x96 RGB888

static int ei_camera_get_data(size_t offset, size_t length, float *out_ptr) {
  size_t pixel_ix = offset * 3;
  size_t bytes_left = length;
  size_t out_ptr_ix = 0;
  while (bytes_left != 0) {
    uint8_t r = snapshot_buf[pixel_ix];
    uint8_t g = snapshot_buf[pixel_ix + 1];
    uint8_t b = snapshot_buf[pixel_ix + 2];
    // Grayscale model: pack gray value as EI expects (r=g=b)
    float gray = 0.299f * r + 0.587f * g + 0.114f * b;
    uint8_t v = (uint8_t)gray;
    out_ptr[out_ptr_ix] = (float)((v << 16) + (v << 8) + v);
    out_ptr_ix++;
    pixel_ix += 3;
    bytes_left--;
  }
  return 0;
}

static bool cameraBegin() {
  pinMode(CAM_POWER_GPIO, OUTPUT);
  digitalWrite(CAM_POWER_GPIO, LOW);
  delay(500);

  camera_config_t config = {};
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  config.pin_d0 = Y2_GPIO_NUM;
  config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM;
  config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM;
  config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM;
  config.pin_d7 = Y9_GPIO_NUM;
  config.pin_xclk = XCLK_GPIO_NUM;
  config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM;
  config.pin_href = HREF_GPIO_NUM;
  config.pin_sccb_sda = SIOD_GPIO_NUM;
  config.pin_sccb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = -1;
  config.pin_reset = -1;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_RGB565;
  config.frame_size = FRAMESIZE_QVGA;  // 320x240
  config.jpeg_quality = 12;
  config.fb_count = 2;
  config.fb_location = CAMERA_FB_IN_PSRAM;
  config.grab_mode = CAMERA_GRAB_LATEST;

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Camera init failed: 0x%x\n", err);
    return false;
  }
  sensor_t *sensor = esp_camera_sensor_get();
  if (sensor) sensor->set_vflip(sensor, 1);
  Serial.println("Camera ready");
  return true;
}

// ---- Sound (merged from the sound-test project, 2026-12-27) ----
// Verified on hardware: volume 100 / amplitude 24000 was clearly audible
// but a little loud, so this merged version uses volume 80 / amplitude
// 16000. Adjust kAmplitude (waveform size) or setSpeakerVolume (gain)
// if it is still too loud or too quiet.
static const int kSampleRate = 16000;
static const int kToneMs = 250;
static const int kTailSilenceMs = 100;
static const int kFadeMs = 10;
static const int16_t kAmplitude = 16000;  // of 32767
static const int kSpeakerVolume = 80;     // of 100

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

static bool soundBegin() {
  // AtomS3 pinmap: SDA=38, SCL=39, DIN=7, WS=6, DOUT=5, BCK=8.
  soundReady = echobase.init(kSampleRate, 38, 39, 7, 6, 5, 8, Wire);
  if (!soundReady) {
    Serial.println("sound: init FAILED (continuing without sound)");
    return false;
  }
  echobase.setSpeakerVolume(kSpeakerVolume);
  echobase.setMute(true);
  Serial.println("sound: init OK");
  return true;
}

static void playTone(int hz) {
  if (!soundReady) return;
  const int fadeFrames = kSampleRate * kFadeMs / 1000;
  for (int i = 0; i < kTotalFrames; i++) {
    int16_t sample = 0;
    if (i < kToneFrames) {
      double phase = 2.0 * PI * hz * i / kSampleRate;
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
  echobase.setMute(false);
  delay(10);
  echobase.play((const uint8_t *)toneBuffer, (int)sizeof(toneBuffer), false);
  delay(100);
  echobase.setMute(true);
}

// Tone per hand. background never plays.
static int toneHzForLabel(const char *label) {
  if (strcmp(label, "rock") == 0) return 440;
  if (strcmp(label, "scissors") == 0) return 660;
  if (strcmp(label, "paper") == 0) return 880;
  return 0;
}

// Stable-detection state (revised 2026-12-27 after hardware feedback):
// - Among rock/scissors/paper only, a hand qualifies when its
//   probability is at least 0.50 AND at least 0.30 above the
//   runner-up hand. (The old ">= 0.8" rule was too strict.)
// - The same hand qualifying 3 times in a row plays its tone once.
// - While that hand keeps qualifying, it does not repeat. But after
//   2 consecutive non-qualifying results (hand removed, background,
//   unclear), the suppression resets, so showing the same hand again
//   plays again. (The old rule needed a stable background >= 0.8
//   three times to reset, which often never happened.)
static const float kMinTopProbability = 0.50f;
static const float kMinMargin = 0.30f;
static const int kStableCount = 3;
static const int kResetCount = 2;

static const char *candidateLabel = nullptr;
static int candidateCount = 0;
static const char *announcedLabel = nullptr;
static int nonQualifyingStreak = 0;

static void handlePrediction(float rock, float scissors, float paper) {
  const char *labels[3] = {"rock", "scissors", "paper"};
  float values[3] = {rock, scissors, paper};
  int top = 0;
  for (int i = 1; i < 3; i++) {
    if (values[i] > values[top]) top = i;
  }
  float runnerUp = 0.0f;
  for (int i = 0; i < 3; i++) {
    if (i != top && values[i] > runnerUp) runnerUp = values[i];
  }

  bool qualifies = values[top] >= kMinTopProbability &&
                   (values[top] - runnerUp) >= kMinMargin;
  if (!qualifies) {
    candidateLabel = nullptr;
    candidateCount = 0;
    nonQualifyingStreak++;
    if (nonQualifyingStreak >= kResetCount) {
      announcedLabel = nullptr;
    }
    return;
  }
  nonQualifyingStreak = 0;

  if (candidateLabel != nullptr &&
      strcmp(candidateLabel, labels[top]) == 0) {
    candidateCount++;
  } else {
    candidateLabel = labels[top];
    candidateCount = 1;
  }
  if (candidateCount < kStableCount) return;

  if (announcedLabel != nullptr &&
      strcmp(announcedLabel, labels[top]) == 0) {
    return;  // same hand still showing: do not repeat
  }
  announcedLabel = labels[top];
  int hz = toneHzForLabel(labels[top]);
  Serial.printf("sound: %s -> %d Hz (p=%.2f, margin=%.2f)\n", labels[top],
                hz, values[top], values[top] - runnerUp);
  if (hz > 0) playTone(hz);
}

void setup() {
  Serial.begin(115200);
  // Native USB CDC re-enumerates on reboot; wait so early lines survive.
  delay(2500);
  Serial.println("rps-edge-ai: inference + sound");
  soundBegin();
  snapshot_buf = (uint8_t *)ps_malloc(
      EI_CLASSIFIER_INPUT_WIDTH * EI_CLASSIFIER_INPUT_HEIGHT * 3);
  if (!snapshot_buf) {
    Serial.println("ERR: snapshot buffer allocation failed");
    return;
  }
  if (!cameraBegin()) {
    Serial.println("STOP: camera not working.");
    return;
  }
}

void loop() {
  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) {
    Serial.println("Camera capture failed");
    delay(1000);
    return;
  }
  // RGB565 QVGA -> RGB888, then crop/resize to 96x96 via EI helper
  uint8_t *rgb888 = (uint8_t *)ps_malloc(fb->width * fb->height * 3);
  if (!rgb888) {
    esp_camera_fb_return(fb);
    Serial.println("ERR: rgb888 allocation failed");
    delay(1000);
    return;
  }
  fmt2rgb888(fb->buf, fb->len, PIXFORMAT_RGB565, rgb888);
  // Center-crop to square, then nearest-neighbor resize to 96x96.
  // (Matches Edge Impulse "Fit shortest axis" preprocessing closely enough.)
  {
    int srcW = fb->width, srcH = fb->height;
    int crop = srcW < srcH ? srcW : srcH;
    int x0 = (srcW - crop) / 2, y0 = (srcH - crop) / 2;
    for (int y = 0; y < EI_CLASSIFIER_INPUT_HEIGHT; y++) {
      int sy = y0 + (y * crop) / EI_CLASSIFIER_INPUT_HEIGHT;
      for (int x = 0; x < EI_CLASSIFIER_INPUT_WIDTH; x++) {
        int sx = x0 + (x * crop) / EI_CLASSIFIER_INPUT_WIDTH;
        const uint8_t *p = rgb888 + (sy * srcW + sx) * 3;
        uint8_t *q = snapshot_buf +
                     (y * EI_CLASSIFIER_INPUT_WIDTH + x) * 3;
        q[0] = p[0]; q[1] = p[1]; q[2] = p[2];
      }
    }
  }
  free(rgb888);
  esp_camera_fb_return(fb);

  ei::signal_t signal;
  signal.total_length = EI_CLASSIFIER_INPUT_WIDTH * EI_CLASSIFIER_INPUT_HEIGHT;
  signal.get_data = &ei_camera_get_data;

  ei_impulse_result_t result = {0};
  EI_IMPULSE_ERROR err = run_classifier(&signal, &result, false);
  if (err != EI_IMPULSE_OK) {
    Serial.printf("ERR: run_classifier failed (%d)\n", err);
    delay(1000);
    return;
  }

  Serial.printf("Predictions (DSP %d ms, classification %d ms):\n",
                result.timing.dsp, result.timing.classification);
  float rock = 0.0f, scissors = 0.0f, paper = 0.0f;
  for (size_t ix = 0; ix < EI_CLASSIFIER_LABEL_COUNT; ix++) {
    Serial.printf("  %s: %.5f\n", result.classification[ix].label,
                  result.classification[ix].value);
    if (strcmp(result.classification[ix].label, "rock") == 0) {
      rock = result.classification[ix].value;
    } else if (strcmp(result.classification[ix].label, "scissors") == 0) {
      scissors = result.classification[ix].value;
    } else if (strcmp(result.classification[ix].label, "paper") == 0) {
      paper = result.classification[ix].value;
    }
  }
  handlePrediction(rock, scissors, paper);
  delay(500);
}
