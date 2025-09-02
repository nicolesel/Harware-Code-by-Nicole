#include "detection_task.h"
#include <Arduino.h>
#include <time.h>
#include "config.h"
#include "types.h"
#include "animal.h"

static void getTimeStr(char* buffer, size_t len) {
  time_t now = time(nullptr);
  struct tm ti;
  localtime_r(&now, &ti);
  strftime(buffer, len, "%Y-%m-%d %H:%M:%S", &ti);
}

static void readSensorsTask(void* pv) {
  QueueHandle_t detectionQueue = static_cast<QueueHandle_t>(pv);
  pinMode(cfg::SENSOR_PIN, INPUT_PULLUP);

  bool prev = false;
  unsigned long lastDetection = 0;
  int ticks = 0;

  for (;;) {
    bool currentMotion = (digitalRead(cfg::SENSOR_PIN) == LOW);

    if (currentMotion != prev) { prev = currentMotion; ticks = 0; }

    if (currentMotion) {
      // Send detection if min gap ms passed since last detection 
      if (millis() - lastDetection > cfg::MIN_GAP_MS) {
        MotionData detection{};
        detection.id     = cfg::FIELD_ID;
        detection.type   = DetectType::Hardware;
        detection.animal = getAnimal();
        getTimeStr(detection.time, sizeof(detection.time));
        xQueueSend(detectionQueue, &detection, pdMS_TO_TICKS(10));
        lastDetection = millis();
        printf("🔍 SENSOR ACTIVATED\n");
      }

      // If been activated too many times in a row → fail
      if (ticks == cfg::FAIL_TICKS) {
        MotionData detection{};
        detection.id   = cfg::FIELD_ID;
        detection.type = DetectType::Fail;
        getTimeStr(detection.time, sizeof(detection.time));
        xQueueSend(detectionQueue, &detection, pdMS_TO_TICKS(10));
        printf("⚠️ SENSOR FAILED\n");
        vTaskDelete(nullptr); //TODO what we do here
      }
      ++ticks;
    }

    vTaskDelay(pdMS_TO_TICKS(cfg::TICK_MS));
  }
}

void start_detection_task(QueueHandle_t detectionQueue) {
  xTaskCreate(readSensorsTask, "readSensors", 4096, detectionQueue, 1, nullptr);
}
