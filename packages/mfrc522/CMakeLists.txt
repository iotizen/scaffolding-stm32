# Vendor miguelbalboa/rfid (MFRC522) + shim Arduino minimal untuk STM32F1
# CMSIS-only. Source C++ ikut terkompilasi ke app pemakai (INTERFACE_SOURCES);
# app wajib mengaktifkan bahasa CXX (project(... LANGUAGES C CXX ASM)).

add_library(stm32_mfrc522 INTERFACE)

target_include_directories(stm32_mfrc522 INTERFACE
  ${CMAKE_CURRENT_SOURCE_DIR}/include
  ${CMAKE_CURRENT_SOURCE_DIR}/third_party/MFRC522
)

target_sources(stm32_mfrc522 INTERFACE
  ${CMAKE_CURRENT_SOURCE_DIR}/src/arduino_shim.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/third_party/MFRC522/MFRC522.cpp
)

target_compile_features(stm32_mfrc522 INTERFACE cxx_std_11)
target_link_libraries(stm32_mfrc522 INTERFACE stm32_drivers)
