cmake_minimum_required(VERSION 3.20)

# CXX diaktifkan karena @stm32/mfrc522 (vendored MFRC522.cpp + shim) memakai C++.
project(rfid-reader-lib LANGUAGES C CXX ASM)

# deps.cmake di-generate pnpm dari dependency workspace (lihat scripts/)
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/deps.cmake)

add_executable(rfid-reader-lib src/rfid-reader-lib.cpp)
target_include_directories(rfid-reader-lib PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(rfid-reader-lib PRIVATE ${STM32_APP_LIBS})

include(${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/stm32.cmake)
stm32_add_firmware(rfid-reader-lib)
