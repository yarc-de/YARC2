# @file    CMakeLists.txt
# @brief   Komponente `drivers`: SH1106-Treiber aus der Test-App, Pixelschriften (erzeugt).
# @layer   drivers
# @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
idf_component_register(
    SRCS "sh1106.c" "pixel_font.c" "pixel_fonts.c"
    INCLUDE_DIRS "include"
    REQUIRES esp_driver_i2c
)
