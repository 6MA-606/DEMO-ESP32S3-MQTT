idf_component_register(SRCS "app_main.c" "mqtt_helper.c"
                    PRIV_REQUIRES mqtt nvs_flash esp_netif
                    INCLUDE_DIRS ".")
