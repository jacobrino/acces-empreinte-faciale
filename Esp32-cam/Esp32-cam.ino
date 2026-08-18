#include "esp_camera.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <base64.h>

// ===========================
// WIFI
// ===========================
const char* ssid = "Spray_info_2Gh";
const char* password = "Fand.007aon!!##";

// ===========================
// SERVEUR FLASK
// ===========================
String serverUrl = "http://192.168.1.252:8000/api/recognize";  
// ⚠️ Mets l’IP de ton PC + port de server.py

// ===========================
// CAMERA PINOUT ESP32-CAM
// ===========================
#define PWDN_GPIO_NUM     32
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM      0
#define SIOD_GPIO_NUM     26
#define SIOC_GPIO_NUM     27
#define Y9_GPIO_NUM       35
#define Y8_GPIO_NUM       34
#define Y7_GPIO_NUM       39
#define Y6_GPIO_NUM       36
#define Y5_GPIO_NUM       21
#define Y4_GPIO_NUM       19
#define Y3_GPIO_NUM       18
#define Y2_GPIO_NUM        5
#define VSYNC_GPIO_NUM    25
#define HREF_GPIO_NUM     23
#define PCLK_GPIO_NUM     22

// ===========================
// FLASH LED
// ===========================
#define FLASH_PIN 4   // GPIO4 ou GPIO de ta LED

// ===========================
// SETUP CAMERA
// ===========================
void startCamera() {
  camera_config_t config;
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
  config.pin_sscb_sda = SIOD_GPIO_NUM;
  config.pin_sscb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;

  config.frame_size = FRAMESIZE_VGA;  // meilleure détection
  config.jpeg_quality = 10;
  config.fb_count = 1;

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Camera init failed : 0x%x\n", err);
    return;
  }
}

// ===========================
// CAPTURE + ENVOI AU SERVEUR
// ===========================
void sendPhotoToServer() {
  // Allume la LED pour le flash
  digitalWrite(FLASH_PIN, HIGH);
  delay(100); // 100 ms pour illuminer correctement

  camera_fb_t * fb = esp_camera_fb_get();
  if (!fb) {
    Serial.println("Erreur capture.");
    digitalWrite(FLASH_PIN, LOW);
    return;
  }

  // Convertir JPEG → Base64
  String b64 = base64::encode(fb->buf, fb->len);
  esp_camera_fb_return(fb);

  // Éteindre la LED
  digitalWrite(FLASH_PIN, LOW);

  // Création JSON
  String jsonData = "{\"image\":\"" + b64 + "\"}";

  HTTPClient http;
  http.begin(serverUrl);
  http.addHeader("Content-Type", "application/json");

  int httpCode = http.POST(jsonData);

  if (httpCode > 0) {
    Serial.println("HTTP code : " + String(httpCode));
    String payload = http.getString();
    Serial.println(payload);
  } else {
    Serial.println("HTTP POST failed : " + http.errorToString(httpCode));
  }

  http.end();
}

// ===========================
// SETUP
// ===========================
void setup() {
  Serial.begin(115200);

  pinMode(FLASH_PIN, OUTPUT);
  digitalWrite(FLASH_PIN, LOW);

  WiFi.begin(ssid, password);
  Serial.print("Connexion WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi connecté !");
  Serial.println(WiFi.localIP());

  startCamera();
}

// ===========================
// LOOP
// ===========================
void loop() {
  sendPhotoToServer();
  delay(3000); // envoie toutes les 3 secondes
}
