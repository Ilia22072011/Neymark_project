#include "esp_camera.h"
#include <WiFi.h>
#include "esp_http_server.h"
#include <WiFiUdp.h> // ДОБАВЛЕНО: Библиотека для UDP

// Распиновка камеры AI-Thinker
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

httpd_handle_t camera_httpd = NULL;
WiFiServer cmdServer(81); // Сервер команд


WiFiUDP udpLog;
const char* broadcastIP = "192.168.4.255"; // Широковещательный адрес сети ESP32
const int udpPort = 8282;

void remoteLog(String msg) {
  udpLog.beginPacket(broadcastIP, udpPort);
  udpLog.print(msg);
  udpLog.endPacket();
}


#define PART_BOUNDARY "123456789000000000000987654321"
static const char* _STREAM_CONTENT_TYPE = "multipart/x-mixed-replace;boundary=" PART_BOUNDARY;
static const char* _STREAM_BOUNDARY = "\r\n--" PART_BOUNDARY "\r\n";
static const char* _STREAM_PART = "Content-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n";

esp_err_t stream_handler(httpd_req_t *req) {
  camera_fb_t * fb = NULL;
  esp_err_t res = OK;
  char part_buf[64];

  res = httpd_resp_set_type(req, _STREAM_CONTENT_TYPE);
  if(res != OK){
    return res;
  }

  while(true){
    fb = esp_camera_fb_get();
    if (!fb) {
      Serial.println("ОШИБКА: Не удалось получить кадр с камеры");
      res = ESP_FAIL;
      break;
    }
    
    // ПРАВИЛЬНЫЙ ПОРЯДОК: Сначала заголовок, потом картинка, потом разделитель
    size_t hlen = snprintf(part_buf, 64, _STREAM_PART, fb->len);
    res = httpd_resp_send_chunk(req, (const char *)part_buf, hlen);
    
    if(res == OK){
      res = httpd_resp_send_chunk(req, (const char *)fb->buf, fb->len);
    }
    if(res == OK){
      res = httpd_resp_send_chunk(req, _STREAM_BOUNDARY, strlen(_STREAM_BOUNDARY));
    }
    
    esp_camera_fb_return(fb);
    if(res != OK) break;
  }
  return res;
}

void setup() {
  Serial.begin(9600); // Оставляем 9600 для Arduino
  Serial.setDebugOutput(true);
  Serial.println("\n--- Запуск ESP32-CAM ---");
  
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



  WiFi.softAP("ESP32_Robot", "12345678");
  
  if(psramFound()){
    config.frame_size = FRAMESIZE_VGA;
    config.jpeg_quality = 10;
    config.fb_count = 2;
    Serial.println("PSRAM найдена, качество высокое");
  } else {
    config.frame_size = FRAMESIZE_QVGA;
    config.jpeg_quality = 12;
    config.fb_count = 1;
    Serial.println("ВНИМАНИЕ: PSRAM отключена, качество снижено");
  }

  // Проверка инициализации
  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("КРИТИЧЕСКАЯ ОШИБКА КАМЕРЫ: 0x%x\n", err);
    return; // Останавливаем выполнение, если шлейф отошел или сгорела матрица
  }
  
  WiFi.softAP("ESP32_Robot", "12345678");
  Serial.print("Сеть создана. IP для видео: http://");
  Serial.print(WiFi.softAPIP());
  Serial.println("/stream");
  remoteLog("ESP32 Запущена. Ожидание команд...");

  httpd_config_t http_conf = HTTPD_DEFAULT_CONFIG();
  if (httpd_start(&camera_httpd, &http_conf) == ESP_OK) {
    httpd_uri_t stream_uri = { .uri = "/stream", .method = HTTP_GET, .handler = stream_handler, .user_ctx = NULL };
    httpd_register_uri_handler(camera_httpd, &stream_uri);
  }

  cmdServer.begin();
}

void loop() {
  WiFiClient client = cmdServer.available();
  if (client) {
    client.setTimeout(50);
    String cmd = client.readStringUntil('\n');
    cmd.trim();
    if (cmd.length() > 0) {
      Serial.println(cmd);
      remoteLog("CMD RECEIVED & SENT TO ARDUINO: " + cmd);
    }
    client.stop();
  }
}
