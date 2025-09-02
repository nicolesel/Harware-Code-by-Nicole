#pragma once
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

void start_detection_task(QueueHandle_t detectionQueue);
