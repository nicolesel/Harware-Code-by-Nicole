#pragma once
#include <Arduino.h>
#include "esp_camera.h"

typedef struct {
    bool  found;
    float conf;    // 0..1
    float x;       // centro (0..1)
    float y;       // centro (0..1)
    float w;       // ancho (0..1)
    float h;       // alto  (0..1)
} AnimalDet;

bool animal_init();  // Llamar una vez al inicio
bool getAnimal(); // true si hay animal
