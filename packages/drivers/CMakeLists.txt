# Driver bersama. Memakai INTERFACE_SOURCES agar source ikut terkompilasi
# ke setiap firmware yang memakai package ini (tanpa file .a per app).

add_library(stm32_drivers INTERFACE)

target_include_directories(stm32_drivers INTERFACE
  ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_sources(stm32_drivers INTERFACE
  ${CMAKE_CURRENT_SOURCE_DIR}/src/rcc.c
  ${CMAKE_CURRENT_SOURCE_DIR}/src/gpio.c
  ${CMAKE_CURRENT_SOURCE_DIR}/src/delay.c
)

target_link_libraries(stm32_drivers INTERFACE stm32f1_device)
