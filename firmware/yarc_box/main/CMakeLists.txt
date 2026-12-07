# @file    CMakeLists.txt
# @brief   Komponente `main`: Schichten core, hal, services und app der Box-Firmware.
# @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
idf_component_register(
    SRCS
        "main.cpp"
        # core
        "core/text_catalog.cpp"
        "core/geo.cpp"
        "core/utc_time.cpp"
        "core/distance_format.cpp"
        "core/time_format.cpp"
        "core/game_engine.cpp"
        "core/game_texts.cpp"
        "core/rescue_code_input.cpp"
        "core/nmea_parser.cpp"
        "core/gps_measurement.cpp"
        "core/adventure_id.cpp"
        "core/log_entry.cpp"
        "core/cbor.cpp"
        "core/params_codec.cpp"
        "core/adventure_codec.cpp"
        # hal
        "hal/event_queue.cpp"
        "hal/power_hw.cpp"
        "hal/display.cpp"
        "hal/buzzer.cpp"
        "hal/main_button.cpp"
        "hal/boot_button.cpp"
        "hal/gps.cpp"
        "hal/led_ring.cpp"
        "hal/servo.cpp"
        # services
        "services/power_manager.cpp"
        "services/storage.cpp"
        "services/activity_log.cpp"
        "services/lock_controller.cpp"
        "services/ble_service.cpp"
        "services/adventure_store.cpp"
        # app
        "app/screens.cpp"
        "app/box_controller.cpp"
        "app/test_adventure.cpp"
        "app/debug_console.cpp"
        "app/ble_commands.cpp"
    INCLUDE_DIRS "core" "hal" "services" "app"
    PRIV_REQUIRES
        drivers
        esp_driver_gpio esp_driver_i2c esp_driver_ledc esp_driver_uart console nvs_flash bt
        esp_adc esp_timer esp_psram spi_flash
        esp_app_format app_update espcoredump
)
