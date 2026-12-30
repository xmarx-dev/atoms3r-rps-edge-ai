#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include "esp_camera.h"
#include "img_converters.h"

// AtomS3R-CAM (GC0308) pin map, per M5Stack official docs.
#define CAM_POWER_GPIO 18  // pull LOW before camera init to enable power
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

static const char *AP_SSID = "AtomS3R-CAM";
static const char *AP_PASS = "change-me-please";

WebServer server(80);

static bool captureJpeg(uint8_t **jpgBuf, size_t *jpgLen) {
  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) return false;
  bool ok = fmt2jpg(fb->buf, fb->len, fb->width, fb->height,
                    PIXFORMAT_RGB565, 80, jpgBuf, jpgLen);
  esp_camera_fb_return(fb);
  return ok;
}

static void handleRoot() {
  server.send(200, "text/html",
              "<html><body><h2>AtomS3R-CAM</h2>"
              "<img src=\"/stream\" style=\"width:100%;max-width:640px\">"
              "<p><a href=\"/capture\">capture one frame (JPEG)</a></p>"
              "</body></html>");
}

static void handleCapture() {
  uint8_t *jpgBuf = nullptr;
  size_t jpgLen = 0;
  if (!captureJpeg(&jpgBuf, &jpgLen)) {
    server.send(500, "text/plain", "capture failed");
    return;
  }
  server.sendHeader("Content-Disposition", "inline; filename=capture.jpg");
  server.setContentLength(jpgLen);
  server.send(200, "image/jpeg", "");
  server.client().write(jpgBuf, jpgLen);
  free(jpgBuf);
}

static void handleStream() {
  WiFiClient client = server.client();
  client.print("HTTP/1.1 200 OK\r\n"
               "Content-Type: multipart/x-mixed-replace; boundary=frame\r\n\r\n");
  while (client.connected()) {
    uint8_t *jpgBuf = nullptr;
    size_t jpgLen = 0;
    if (!captureJpeg(&jpgBuf, &jpgLen)) {
      delay(100);
      continue;
    }
    client.printf("--frame\r\nContent-Type: image/jpeg\r\n"
                  "Content-Length: %u\r\n\r\n", (unsigned)jpgLen);
    client.write(jpgBuf, jpgLen);
    client.print("\r\n");
    free(jpgBuf);
    delay(100);  // about 10 fps is plenty for checking the view
  }
}

static bool cameraBegin() {
  pinMode(CAM_POWER_GPIO, OUTPUT);
  digitalWrite(CAM_POWER_GPIO, LOW);  // enable camera power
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
  config.pin_pwdn = -1;   // power handled manually above
  config.pin_reset = -1;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_RGB565;  // GC0308 has no JPEG output
  config.frame_size = FRAMESIZE_QVGA;      // 320x240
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
  if (sensor) {
    sensor->set_vflip(sensor, 1);  // match official ESPHome config
  }
  Serial.println("Camera ready");
  return true;
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("rps-edge-ai step1: camera check");

  if (!cameraBegin()) {
    Serial.println("STOP: camera not working. Check power/cable.");
    return;
  }

  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASS);
  Serial.printf("Open http://%s/ in a browser\n",
                WiFi.softAPIP().toString().c_str());

  server.on("/", handleRoot);
  server.on("/capture", handleCapture);
  server.on("/stream", handleStream);
  server.begin();
  Serial.println("Web server started");
}

void loop() {
  server.handleClient();
  delay(2);
}
