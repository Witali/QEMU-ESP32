idf_component_register(SRCS "esp_hid_host_main.c" "esp_hid_gap.c"
                           "uart2_hci.c" "h4_stream.c" "association.c"
                       INCLUDE_DIRS "."
                       REQUIRES esp_hid bt esp_driver_uart
                       PRIV_REQUIRES nvs_flash)
