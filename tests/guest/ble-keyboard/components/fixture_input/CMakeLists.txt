idf_component_register(SRCS "controller/pm_ble_game.c"
  "protocol/keyboard_report.c" "protocol/keyboard_latch.c"
  "protocol/keyboard_glyph.c" "protocol/keyboard_scan.c"
  INCLUDE_DIRS "include" REQUIRES bt esp_hid esp_timer nvs_flash)
if(NOT CMAKE_BUILD_EARLY_EXPANSION)
  if(CONFIG_PM_BLE_FIXTURE_COMPATIBLE)
    set(fixture_compatible 1)
    if(NOT CONFIG_BT_NIMBLE_SM_SC_ONLY EQUAL 0 OR NOT CONFIG_BT_NIMBLE_SM_LEGACY OR
       NOT CONFIG_BT_NIMBLE_SM_LVL EQUAL 2)
      message(FATAL_ERROR "Named Compatible diagnostic requires genuine SC and Legacy level2")
    endif()
  else()
    set(fixture_compatible 0)
    if(NOT CONFIG_BT_NIMBLE_SM_SC_ONLY EQUAL 1 OR CONFIG_BT_NIMBLE_SM_LEGACY)
      message(FATAL_ERROR "Named Strict diagnostic requires genuine SC-only security")
    endif()
  endif()
  target_compile_definitions(${COMPONENT_LIB} PRIVATE PM_KT_DISCOVERY_ALL=1
    PM_KT_SCAN_CAPACITY=16 PM_BLE_SECURITY_COMPATIBLE=${fixture_compatible})
  if(NOT CONFIG_IDF_TARGET_ESP32 OR NOT CONFIG_BT_CONTROLLER_DISABLED OR
     CONFIG_BT_CONTROLLER_ENABLED OR CONFIG_BT_BLUEDROID_ENABLED OR
     NOT CONFIG_BT_NIMBLE_ENABLED OR NOT CONFIG_BT_NIMBLE_TRANSPORT_UART OR
     NOT CONFIG_BT_NIMBLE_TRANSPORT_UART_PORT EQUAL 2 OR
     NOT CONFIG_BT_NIMBLE_HCI_UART_BAUDRATE EQUAL 115200 OR
     NOT CONFIG_BT_NIMBLE_HCI_UART_FLOW_CTRL EQUAL 0 OR
     NOT CONFIG_BT_NIMBLE_HID_SERVICE OR NOT CONFIG_BT_NIMBLE_SECURITY_ENABLE OR
     NOT CONFIG_BT_NIMBLE_NVS_PERSIST OR
     NOT CONFIG_BT_NIMBLE_HS_PVCY OR
     NOT CONFIG_BT_NIMBLE_SM_SC OR CONFIG_BT_NIMBLE_SM_SC_DEBUG_KEYS)
    message(FATAL_ERROR "Diagnostic guest requires external UART2 NimBLE with unchanged SC security")
  endif()
endif()
