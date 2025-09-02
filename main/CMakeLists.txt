idf_component_register(
    SRCS "wifi_manager.cpp" "sender.cpp" "detection_task.cpp" "animal.cpp" "main.cpp"
    INCLUDE_DIRS "."
    REQUIRES 
        arduino-esp32
        esp_http_client 
        esp_wifi 
        nvs_flash 
        json
        esp_timer
)

# Add Arduino specific configurations
target_compile_options(${COMPONENT_LIB} PRIVATE 
    -DARDUINO_ARCH_ESP32=1
    -DESP32=1
    -DCORE_DEBUG_LEVEL=0
)

# Enable C++17 support
target_compile_features(${COMPONENT_LIB} PUBLIC cxx_std_17)

# Add Arduino core compilation flags
target_compile_definitions(${COMPONENT_LIB} PRIVATE
    -DARDUINO=100
    -DESP32
)
