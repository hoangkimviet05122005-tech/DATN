idf_component_register(SRCS "http_home.c" "command.c" INCLUDE_DIRS "include"
    REQUIRES sensor device_control esp_http_server json define_parameter esp_timer)
