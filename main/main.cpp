#include <Arduino.h>
#include <esp_log.h>
#include "esp_mac.h"
#include "esp_system.h"
#include "esp_camera.h"

#include "config.h"
#include "types.h"
#include "detection_task.h"
#include "sender.h"
#include "wifi_manager.h"
#include "animal.h"

static QueueHandle_t detectionQueue = nullptr;

void setup() {
  // Silence logs
  esp_log_level_set("*", ESP_LOG_NONE);
  esp_log_level_set("wifi", ESP_LOG_NONE);

  // Wi-Fi: initialize and wait for ip adress 
  wifi::start_sta(cfg::SSID, cfg::PASS);
  while (!wifi::wait_ip(10000)) { 
    printf("❌ Error on Wi-Fi. Retrying...\n");
  }

  // Time zone for israel
  setenv("TZ", cfg::TZ, 1);
  tzset();
  configTime(7200, 0, "pool.ntp.org", "time.nist.gov");

  // Queue + tasks
  detectionQueue = xQueueCreate(10, sizeof(MotionData));

  // inicializar cámara primero...
  camera_config_t config = { /*...*/ };
  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Error cámara: 0x%x\n", err);
    return;
  }

  if (!animal_init()) {
    Serial.println("No se pudo inicializar modelo");
    return;
  }
  
  start_detection_task(detectionQueue);
  start_sender_task(detectionQueue);

  printf("✅ setup() done!\n");
}

void loop() {
  // Supervise Wi-Fi connection
  if (!wifi::is_connected()) {
    printf("📡 Wi-Fi lost. Retrying...\n");
    bool ok = wifi::reconnect_blocking(10, 1000); // 10 trials, 1s each
    if (ok) {
      printf("✅ Wi-Fi reconnected\n");
    } else {
      printf("❌ Could not reconnect to wifi\n");
    }
  }
  delay(1000);
}

// Wrapper ESP-IDF → Arduino
extern "C" void app_main(void) {
  initArduino();
  setup();
  for (;;) { loop(); vTaskDelay(1); }
}
