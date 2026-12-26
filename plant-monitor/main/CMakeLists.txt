idf_component_register(SRCS "main.c" "moisture.c" "relay.c"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES driver esp_adc)
