cmake_minimum_required(VERSION 3.20)

project(dispenser_modbus_rtu LANGUAGES C ASM)

include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/deps.cmake)

add_executable(dispenser_modbus_rtu src/dispenser.c src/event.c src/drivers/pwm_pb9.c src/log_monitor.c src/oled.c)
target_include_directories(dispenser_modbus_rtu PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(dispenser_modbus_rtu PRIVATE ${STM32_APP_LIBS})

include(${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/stm32.cmake)
stm32_add_firmware(dispenser_modbus_rtu)
