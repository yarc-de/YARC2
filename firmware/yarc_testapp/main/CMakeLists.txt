idf_component_register(
    SRCS "main.c" "power.c" "sh1106.c" "font5x7.c" "test_display.c" "test_servo.c" "test_5v.c" "test_piezo.c" "test_button.c" "test_gps.c" "power_mgr.c" "ui.c"
    INCLUDE_DIRS "."
    PRIV_REQUIRES esp_driver_i2c esp_driver_gpio esp_driver_ledc esp_driver_uart esp_adc esp_timer esp_psram spi_flash
)
