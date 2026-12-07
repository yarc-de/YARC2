# ─────────────────────────────────────────────────────────────────────────────
# @file    CMakeLists.txt
# @brief   Projektdatei der YARC-Box-Firmware (ESP-IDF v6.0, ESP32-S3).
# @layer   Build
# @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
# ─────────────────────────────────────────────────────────────────────────────
cmake_minimum_required(VERSION 3.22)

# Firmware-Version nach SemVer (Firmware-Konzept 8). Erscheint in
# esp_app_get_description()->version und später in BLE `Info`.
set(PROJECT_VER "0.5.6")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# Nur Komponenten bauen, die tatsächlich angefordert werden (kürzere Bauzeit).
idf_build_set_property(MINIMAL_BUILD ON)

project(yarc_box)
