cmake_minimum_required(VERSION 3.20)

project(ph-sensor LANGUAGES C ASM)

# deps.cmake di-generate pnpm dari dependency workspace (lihat scripts/)
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/deps.cmake)

add_executable(ph-sensor src/ph-sensor.c)
target_include_directories(ph-sensor PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(ph-sensor PRIVATE ${STM32_APP_LIBS})

include(${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/stm32.cmake)
stm32_add_firmware(ph-sensor)
