# Logging serial bersama. INTERFACE_SOURCES agar source ikut terkompilasi
# ke firmware aplikasi (sama polanya dengan stm32_drivers).

add_library(stm32_serial_log INTERFACE)

target_include_directories(stm32_serial_log INTERFACE
  ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_sources(stm32_serial_log INTERFACE
  ${CMAKE_CURRENT_SOURCE_DIR}/src/serial_log.c
)

target_link_libraries(stm32_serial_log INTERFACE stm32_drivers)
