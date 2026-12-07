# ESP-IDF component: the whole library as a component of a plain IDF project (no Arduino core needed).
# Use it with  set(EXTRA_COMPONENT_DIRS <path to this folder>)  in your project's CMakeLists.txt; see docs/IDF.md.
# The Arduino IDE ignores this file.
file(GLOB CASIO_SRCS CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/src/*.cpp")
set(CASIO_REQ driver esp_timer esp_rom esp_hw_support freertos heap)
if(IDF_TARGET STREQUAL "esp32p4")
  list(APPEND CASIO_REQ esp_driver_jpeg)      # hardware JPEG decoder (CasioJpeg::useHardware), ESP-IDF 5.3+
endif()
idf_component_register(
  SRCS ${CASIO_SRCS} "idf/compat/casio_idf_compat.cpp"
  INCLUDE_DIRS "src" "idf/compat"
  REQUIRES ${CASIO_REQ})
# the library is warning-clean under -Wall -Wextra with GCC 13; do not let a newer compiler's new warnings stop the build
target_compile_options(${COMPONENT_LIB} PRIVATE -Wno-error)
