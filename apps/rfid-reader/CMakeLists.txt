cmake_minimum_required(VERSION 3.20)

project(rfid-reader LANGUAGES C ASM)

# deps.cmake di-generate pnpm dari dependency workspace (lihat scripts/)
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/deps.cmake)

add_executable(rfid-reader src/rfid-reader.c src/rc522.c)
target_include_directories(rfid-reader PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(rfid-reader PRIVATE ${STM32_APP_LIBS})

include(${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/stm32.cmake)
stm32_add_firmware(rfid-reader)
