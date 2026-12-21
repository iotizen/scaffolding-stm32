# Device support untuk STM32F103xB (Blue Pill / C8T6).
# INTERFACE target: startup + system init ikut dikompilasi ke firmware aplikasi.

add_library(stm32f1_device INTERFACE)

target_include_directories(stm32f1_device INTERFACE
  ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_definitions(stm32f1_device INTERFACE
  STM32F103xB
)

target_sources(stm32f1_device INTERFACE
  ${CMAKE_CURRENT_SOURCE_DIR}/src/system_stm32f1xx.c
  ${CMAKE_CURRENT_SOURCE_DIR}/src/syscalls.c
  ${CMAKE_CURRENT_SOURCE_DIR}/startup/startup_stm32f103xb.s
)

target_link_options(stm32f1_device INTERFACE
  -T${CMAKE_CURRENT_SOURCE_DIR}/ld/stm32f103xb.ld
)

target_link_libraries(stm32f1_device INTERFACE stm32_cmsis_core)
