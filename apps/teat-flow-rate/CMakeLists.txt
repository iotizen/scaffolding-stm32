cmake_minimum_required(VERSION 3.20)

project(teat-flow-rate LANGUAGES C ASM)

# deps.cmake di-generate pnpm dari dependency workspace (lihat scripts/)
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/deps.cmake)

add_executable(teat-flow-rate src/teat-flow-rate.c src/pwm_pb9.c)
target_include_directories(teat-flow-rate PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(teat-flow-rate PRIVATE ${STM32_APP_LIBS})

include(${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/stm32.cmake)
stm32_add_firmware(teat-flow-rate)
