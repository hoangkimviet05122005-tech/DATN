idf_component_register(SRCS "main.c" "system_manage.c" "setup_network.c" INCLUDE_DIRS "."
    REQUIRES connect_wifi mic_inmp441 speaker face http_audio button define_parameter nvs_flash lwip esp_wifi esp_driver_gpio)


