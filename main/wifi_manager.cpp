#include "wifi_manager.h"
#include <cstdio>
#include <cstring>

#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

#include "nvs_flash.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"

namespace wifi {

static EventGroupHandle_t s_wifi_event_group = nullptr;
static constexpr int WIFI_CONNECTED_BIT = BIT0;

static void wifi_event_handler(void* arg, esp_event_base_t base, int32_t id, void* data) {
  if (base == WIFI_EVENT) {
    if (id == WIFI_EVENT_STA_START || id == WIFI_EVENT_STA_DISCONNECTED) {
      // Starts or retries connection
      esp_wifi_connect();
    }
  } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
    // We have IP → set the bit
    xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
  }
}

void start_sta(const char* ssid, const char* pass) {
  // NVS
  esp_err_t ret = nvs_flash_init();
  if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
    ESP_ERROR_CHECK(nvs_flash_erase());
    ESP_ERROR_CHECK(nvs_flash_init());
  }

  // Stack of network + loop of events + STA interface 
  ESP_ERROR_CHECK(esp_netif_init());
  // If exists, returns ESP_ERR_INVALID_STATE; acceptable for reentrance.
  esp_err_t ev = esp_event_loop_create_default();
  if (ev != ESP_OK && ev != ESP_ERR_INVALID_STATE) ESP_ERROR_CHECK(ev);

  esp_netif_create_default_wifi_sta();

  wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
  ESP_ERROR_CHECK(esp_wifi_init(&cfg));
  ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
  ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));

  wifi_config_t wc = {};
// Copy SSID 
strncpy(reinterpret_cast<char*>(wc.sta.ssid), ssid, sizeof(wc.sta.ssid) - 1);
wc.sta.ssid[sizeof(wc.sta.ssid) - 1] = '\0';

// Copy PASS 
strncpy(reinterpret_cast<char*>(wc.sta.password), pass, sizeof(wc.sta.password) - 1);
wc.sta.password[sizeof(wc.sta.password) - 1] = '\0';
wc.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
  ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wc));

  s_wifi_event_group = xEventGroupCreate();
  ESP_ERROR_CHECK(esp_event_handler_instance_register(
      WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_event_handler, nullptr, nullptr));
  ESP_ERROR_CHECK(esp_event_handler_instance_register(
      IP_EVENT, IP_EVENT_STA_GOT_IP, wifi_event_handler, nullptr, nullptr));

  ESP_ERROR_CHECK(esp_wifi_start());
  printf("🔌 Connecting to Wi-Fi SSID='%s'...\n", ssid);
}

bool wait_ip(uint32_t timeout_ms) {
  EventBits_t bits = xEventGroupWaitBits(
      s_wifi_event_group, WIFI_CONNECTED_BIT, pdFALSE, pdFALSE, pdMS_TO_TICKS(timeout_ms));
  return (bits & WIFI_CONNECTED_BIT);
}

bool is_connected() {
  wifi_ap_record_t ap;
  return (esp_wifi_sta_get_ap_info(&ap) == ESP_OK);
}

bool reconnect_blocking(int max_tries, uint32_t wait_ms) {
  for (int i = 0; i < max_tries; ++i) {
    esp_wifi_connect();
    uint32_t waited = 0;
    // Wait simple incremental to get connected (without blocking other tasks)
    while (waited < wait_ms) {
      if (is_connected()) return true;
      vTaskDelay(pdMS_TO_TICKS(100));
      waited += 100;
    }
  }
  return is_connected();
}

} 
