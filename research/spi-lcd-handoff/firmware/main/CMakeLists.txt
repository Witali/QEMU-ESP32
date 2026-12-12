idf_component_register(SRCS "probe.c" INCLUDE_DIRS "." "${CMAKE_BINARY_DIR}/probe-generated"
  REQUIRES esp_lcd esp_driver_spi esp_driver_gpio esp_driver_uart esp_hw_support esp_timer)
