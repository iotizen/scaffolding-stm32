cmake_minimum_required(VERSION 3.20)

project(blink2 LANGUAGES C ASM)

# deps.cmake di-generate pnpm dari dependency workspace (lihat scripts/)
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/deps.cmake)

add_executable(blink2 src/blink2.c)
target_include_directories(blink2 PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(blink2 PRIVATE ${STM32_APP_LIBS})

include(${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/stm32.cmake)
stm32_add_firmware(blink2)
