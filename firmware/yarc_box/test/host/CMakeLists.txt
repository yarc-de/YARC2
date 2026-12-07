# @file    CMakeLists.txt
# @brief   Unit-Tests der Spiellogik (main/core) auf dem Mac, ohne ESP-IDF.
# @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
#
# Aufruf (aus firmware/yarc_box):
#   cmake -S test/host -B build-host && cmake --build build-host && ctest --test-dir build-host --output-on-failure
cmake_minimum_required(VERSION 3.16)
project(yarc_core_tests CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Wie auf der Box: keine Exceptions, kein RTTI. Warnungen als Fehler.
add_compile_options(-fno-exceptions -fno-rtti -Wall -Wextra -Werror)

set(CORE ${CMAKE_CURRENT_SOURCE_DIR}/../../main/core)
add_executable(core_tests
    test_main.cpp
    test_geo_time.cpp
    test_format.cpp
    test_game_engine.cpp
    test_game_texts.cpp
    test_rescue_code.cpp
    test_gps.cpp
    test_sim_script.cpp
    test_storage_core.cpp
    test_cbor.cpp
    test_params.cpp
    test_adventure_codec.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../main/app/test_adventure.cpp
    ${CORE}/text_catalog.cpp
    ${CORE}/geo.cpp
    ${CORE}/utc_time.cpp
    ${CORE}/distance_format.cpp
    ${CORE}/time_format.cpp
    ${CORE}/game_engine.cpp
    ${CORE}/game_texts.cpp
    ${CORE}/rescue_code_input.cpp
    ${CORE}/nmea_parser.cpp
    ${CORE}/gps_measurement.cpp
    ${CORE}/adventure_id.cpp
    ${CORE}/log_entry.cpp
    ${CORE}/cbor.cpp
    ${CORE}/params_codec.cpp
    ${CORE}/adventure_codec.cpp
)
target_include_directories(core_tests PRIVATE ${CORE} ${CMAKE_CURRENT_SOURCE_DIR}/../../main/app ${CMAKE_CURRENT_SOURCE_DIR}/../../components/drivers/include)

enable_testing()
add_test(NAME core_tests COMMAND core_tests)
