cmake_minimum_required(VERSION 3.16)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
idf_build_set_property(MINIMAL_BUILD ON)
file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/probe-generated")
project(spi_lcd_handoff_probe)

# Replace only the isolated target's source; never edit the SDK installation.
idf_build_get_property(probe_python PYTHON)
execute_process(COMMAND "${probe_python}" "${CMAKE_SOURCE_DIR}/../prepare.py"
  --idf-root "$ENV{IDF_PATH}" --output "${CMAKE_BINARY_DIR}/probe-generated"
  RESULT_VARIABLE probe_prepare_result)
if(NOT probe_prepare_result EQUAL 0)
  message(FATAL_ERROR "Pinned fixture source preparation failed")
endif()
idf_component_get_property(probe_hw_lib esp_hw_support COMPONENT_LIB)
get_target_property(probe_hw_sources ${probe_hw_lib} SOURCES)
set(probe_spi_matches "")
foreach(probe_source IN LISTS probe_hw_sources)
  get_filename_component(probe_name "${probe_source}" NAME)
  if(probe_name STREQUAL "spi_bus_lock.c")
    list(APPEND probe_spi_matches "${probe_source}")
  endif()
endforeach()
list(LENGTH probe_spi_matches probe_spi_count)
if(NOT probe_spi_count EQUAL 1)
  message(FATAL_ERROR "Exactly one original SPI lock source is required")
endif()
list(REMOVE_ITEM probe_hw_sources ${probe_spi_matches})
set_property(TARGET ${probe_hw_lib} PROPERTY SOURCES "${probe_hw_sources}")
target_sources(${probe_hw_lib} PRIVATE "${CMAKE_BINARY_DIR}/probe-generated/spi_bus_lock.c")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
  "${CMAKE_SOURCE_DIR}/../transport.json" "${CMAKE_SOURCE_DIR}/../prepare.py"
  "$ENV{IDF_PATH}/components/esp_hw_support/spi_bus_lock.c")
