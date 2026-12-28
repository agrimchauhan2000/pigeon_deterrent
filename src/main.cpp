#include <Arduino.h>
#include <WiFi.h>
#include "esp_camera.h"

// Replace these with your router's credentials.
const char *WIFI_SSID = "Agrim_4g";
const char *WIFI_PASSWORD = "Agrim@2024";

WiFiServer server(80);

// Freenove ESP32-S3-WROOM camera pinout
#define CAM_PIN_PWDN   -1
#define CAM_PIN_RESET  -1
#define CAM_PIN_XCLK   15
#define CAM_PIN_SIOD   4
#define CAM_PIN_SIOC   5

#define CAM_PIN_Y9     16
#define CAM_PIN_Y8     17
#define CAM_PIN_Y7     18
#define CAM_PIN_Y6     12
#define CAM_PIN_Y5     10
#define CAM_PIN_Y4     8
#define CAM_PIN_Y3     9
#define CAM_PIN_Y2     11

#define CAM_PIN_VSYNC  6
#define CAM_PIN_HREF   7
#define CAM_PIN_PCLK   13

bool startCamera() {
  camera_config_t config = {};

  config.pin_pwdn = CAM_PIN_PWDN;
  config.pin_reset = CAM_PIN_RESET;
  config.pin_xclk = CAM_PIN_XCLK;
  config.pin_sccb_sda = CAM_PIN_SIOD;
  config.pin_sccb_scl = CAM_PIN_SIOC;

  config.pin_d7 = CAM_PIN_Y9;
  config.pin_d6 = CAM_PIN_Y8;
  config.pin_d5 = CAM_PIN_Y7;
  config.pin_d4 = CAM_PIN_Y6;
  config.pin_d3 = CAM_PIN_Y5;
  config.pin_d2 = CAM_PIN_Y4;
  config.pin_d1 = CAM_PIN_Y3;
  config.pin_d0 = CAM_PIN_Y2;

  config.pin_vsync = CAM_PIN_VSYNC;
  config.pin_href = CAM_PIN_HREF;
  config.pin_pclk = CAM_PIN_PCLK;

  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;
  config.frame_size = FRAMESIZE_VGA;
  config.jpeg_quality = 12;
  config.fb_count = 2;
  config.grab_mode = CAMERA_GRAB_LATEST;
  config.fb_location = CAMERA_FB_IN_PSRAM;

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Camera init failed: 0x%x\n", err);
    return false;
  }

  return true;
}

void sendPage(WiFiClient &client) {
  client.println("HTTP/1.1 200 OK");
  client.println("Content-Type: text/html; charset=utf-8");
  client.println("Connection: close");
  client.println();
  client.println(
    "<!doctype html><html><head><title>Pigeon Shoo</title></head>"
    "<body><h1>Pigeon Shoo camera</h1>"
    "<img src='/stream' style='max-width:100%;height:auto'>"
    "</body></html>"
  );
}

void sendStream(WiFiClient &client) {
  client.println("HTTP/1.1 200 OK");
  client.println("Content-Type: multipart/x-mixed-replace; boundary=frame");
  client.println("Cache-Control: no-cache");
  client.println("Connection: close");
  client.println();

  while (client.connected()) {
    camera_fb_t *fb = esp_camera_fb_get();
    if (fb == nullptr) {
      Serial.println("Failed to capture frame");
      delay(20);
      continue;
    }

    client.println("--frame");
    client.println("Content-Type: image/jpeg");
    client.printf("Content-Length: %u\r\n\r\n", fb->len);
    client.write(fb->buf, fb->len);
    client.print("\r\n");

    esp_camera_fb_return(fb);

    // Small pause to limit bandwidth and leave time for Wi-Fi handling.
    delay(10);
  }
}

void handleClient(WiFiClient &client) {
  client.setTimeout(2000);

  String requestLine = client.readStringUntil('\n');
  requestLine.trim();

  // Consume the remaining HTTP request headers.
  while (client.connected()) {
    String line = client.readStringUntil('\n');
    if (line == "\r" || line.length() == 0) {
      break;
    }
  }

  if (requestLine.startsWith("GET /stream")) {
    sendStream(client);
  } else if (requestLine.startsWith("GET / ")) {
    sendPage(client);
  } else {
    client.println("HTTP/1.1 404 Not Found");
    client.println("Connection: close");
    client.println();
  }

  client.stop();
}

void setup() {
  Serial.begin(115200);
  delay(500);

  if (!startCamera()) {
    Serial.println("Restarting in 5 seconds...");
    delay(5000);
    ESP.restart();
  }

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  Serial.print("Connecting to Wi-Fi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println();
  Serial.print("Camera page: http://");
  Serial.println(WiFi.localIP());
  Serial.print("MJPEG stream: http://");
  Serial.print(WiFi.localIP());
  Serial.println("/stream");

  server.begin();
}

void loop() {
  WiFiClient client = server.available();
  if (client) {
    handleClient(client);
  }
}