#pragma once

namespace cfg {
  // Wi-Fi
  inline constexpr const char* SSID = "Nicole";
  inline constexpr const char* PASS = "nikisel1";

  // HTTP
  inline constexpr const char* SERVER_URL = "http://dar.selemnicole.workers.dev/";

  // App
  inline constexpr int  FIELD_ID   = 1;
  inline constexpr int  SENSOR_PIN = 24;
  inline constexpr bool CAMERA     = false;

  // Timings
  inline constexpr unsigned long MIN_GAP_MS = 15000; // debounce time between detections 
  inline constexpr unsigned long TICK_MS    = 200;   // detection task tick
  inline constexpr int           FAIL_TICKS = 60;    // 60*200ms ≈ 12 s active = fail

  // Time zone (Israel) + NTP
  inline constexpr const char* TZ = "IST-2IDT,M3.4.4/26,M10.5.0";
}
