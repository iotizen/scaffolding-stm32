cmake_minimum_required(VERSION 3.20)

project(blink LANGUAGES C ASM)

# deps.cmake di-generate pnpm dari dependency workspace (lihat scripts/)
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/deps.cmake)

add_executable(blink src/main.c)
target_include_directories(blink PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(blink PRIVATE ${STM32_APP_LIBS})
# aktifkan LOG_D sebagai contoh level compile-time
target_compile_definitions(blink PRIVATE SERIAL_LOG_LEVEL=4)

include(${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/stm32.cmake)
stm32_add_firmware(blink)
