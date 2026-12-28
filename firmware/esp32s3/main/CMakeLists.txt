idf_component_register(
  SRCS "main.cpp" "ft813.cpp" "../../core/rpm.cpp" "../../core/gauge.cpp" "../../core/motion.cpp" "../../core/link.cpp" "../../core/meter.cpp" "../../core/scene.cpp" "../../core/font_data.cpp"
  INCLUDE_DIRS "." "../../core"
  REQUIRES esp_driver_spi esp_driver_gpio esp_driver_uart esp_timer nvs_flash)
# ESP-IDF 5.3以降を想定
