cmake_minimum_required(VERSION 3.20)

project(motor-pwm LANGUAGES C ASM)

# deps.cmake di-generate pnpm dari dependency workspace (lihat scripts/)
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/deps.cmake)

add_executable(motor-pwm src/motor-pwm.c)
target_include_directories(motor-pwm PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(motor-pwm PRIVATE ${STM32_APP_LIBS})

include(${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/stm32.cmake)
stm32_add_firmware(motor-pwm)
