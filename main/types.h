#pragma once
#include <Arduino.h>

enum class DetectType : uint8_t { Hardware = 0, Fail = 1 };

struct MotionData {
  int        id;
  bool       animal;
  char       time[30];
  int        code;     
  String     image;
  DetectType type;
};
