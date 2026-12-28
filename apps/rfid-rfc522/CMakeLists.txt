cmake_minimum_required(VERSION 3.20)

project(rfid-rfc522 LANGUAGES C ASM)

# deps.cmake di-generate pnpm dari dependency workspace (lihat scripts/)
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/deps.cmake)

add_executable(rfid-rfc522 src/rfid-rfc522.c src/event.c src/rc522.c src/rfid_fsm.c src/modbus_app.c src/pwm_pb9.c)
target_include_directories(rfid-rfc522 PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(rfid-rfc522 PRIVATE ${STM32_APP_LIBS})
# aktifkan LOG_D agar diagnosa register tetap tercetak
target_compile_definitions(rfid-rfc522 PRIVATE SERIAL_LOG_LEVEL=4)

include(${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/stm32.cmake)
stm32_add_firmware(rfid-rfc522)
