idf_component_register(SRCS "main.c" "system_manage.c" "setup_network.c"
    INCLUDE_DIRS "."
    REQUIRES define_parameter connect_wifi device_control sensor http_home nvs_flash esp_wifi)
