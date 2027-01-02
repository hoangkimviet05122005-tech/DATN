idf_component_register(SRCS "sensor.c" "dht11.c" "mq6.c" "sensor_data.c" INCLUDE_DIRS "include"
    REQUIRES esp_driver_gpio esp_driver_rmt esp_adc esp_timer device_control define_parameter)
