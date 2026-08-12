idf_component_register(
    SRCS "main.cpp" "exchange_display.cpp" 
    INCLUDE_DIRS "."
    REQUIRES led_panel DS3231 DS18B20 nvs_flash esp_event esp_netif esp_eth driver lwip espressif__w5500
)

target_compile_features(${COMPONENT_LIB} PRIVATE cxx_std_17)