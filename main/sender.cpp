#include "sender.h"
#include <Arduino.h>
#include <ArduinoJson.h>
#include <esp_http_client.h>
#include "config.h"
#include "types.h"

static void sendServerTask(void* pv) {
  QueueHandle_t detectionQueue = static_cast<QueueHandle_t>(pv);
  MotionData data;

  esp_http_client_config_t conf = {};                 // zero-init (all to 0/NULL)
  conf.url   = cfg::SERVER_URL;
  conf.method = HTTP_METHOD_POST;
  conf.skip_cert_common_name_check = false;  

  for (;;) {
    if (xQueueReceive(detectionQueue, &data, portMAX_DELAY)) {
      // Build JSON body
      StaticJsonDocument<256> doc;
      doc["id"]          = cfg::FIELD_ID;
      doc["typeRequest"] = (data.type == DetectType::Hardware) ? "hardware" : "fail";
      doc["animal"]      = data.animal;
      doc["time"]        = data.time;
      doc["image"]       = data.image;
      doc["camera"]      = cfg::CAMERA;

      String body;
      serializeJson(doc, body);

      esp_http_client_handle_t client = esp_http_client_init(&conf); //initilize client
      if (client) {
        esp_http_client_set_header(client, "Content-Type", "application/json");
        esp_http_client_set_post_field(client, body.c_str(), body.length());
        esp_err_t err = esp_http_client_perform(client); //POST
        if (err == ESP_OK) {
          data.code = esp_http_client_get_status_code(client);
          printf("📤 Message: %s\n   Code: %d\n", body.c_str(), data.code);
        } else {
          printf("❌ HTTP Error: %s\n", esp_err_to_name(err));
        }
        esp_http_client_cleanup(client);
      }
    }
  }
}

void start_sender_task(QueueHandle_t detectionQueue) {
  xTaskCreatePinnedToCore(sendServerTask, "sendServer", 4096, detectionQueue, 1, nullptr, 1);
}
