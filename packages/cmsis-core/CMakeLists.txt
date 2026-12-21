add_library(stm32_cmsis_core INTERFACE)

target_include_directories(stm32_cmsis_core INTERFACE
  ${CMAKE_CURRENT_SOURCE_DIR}/include
)
