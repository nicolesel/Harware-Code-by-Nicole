#pragma once
#include <stdint.h>

namespace wifi {

// Initialize stack + STA interface, configures SSID/password and starts driver.
void start_sta(const char* ssid, const char* pass);

// Waits to get the ip adress (true if got connectes before de timeout) 
bool wait_ip(uint32_t timeout_ms);

// Fast state: are we connected to AP? 
bool is_connected();

// Blocking retry: tries to reconnect till max_tries with wait_ms. 
// Returns true if reconnected.
bool reconnect_blocking(int max_tries = 10, uint32_t wait_ms = 1000);

} 
