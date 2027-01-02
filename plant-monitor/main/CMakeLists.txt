idf_component_register(SRCS "main.c" "moisture.c" "relay.c" "watering.c" "dht22.c"
                            "sensors.c"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES driver esp_adc esp_timer nvs_flash)
