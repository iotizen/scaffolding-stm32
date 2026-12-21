# Helper bersama untuk semua aplikasi firmware STM32.

function(stm32_add_firmware target)
  set_target_properties(${target} PROPERTIES
    OUTPUT_NAME ${target}
    SUFFIX ".elf"
  )

  target_link_options(${target} PRIVATE
    "-Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/${target}.map"
  )

  add_custom_command(TARGET ${target} POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O ihex $<TARGET_FILE:${target}> ${CMAKE_CURRENT_BINARY_DIR}/${target}.hex
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:${target}> ${CMAKE_CURRENT_BINARY_DIR}/${target}.bin
    COMMAND ${CMAKE_SIZE} $<TARGET_FILE:${target}>
    COMMENT "Generate ${target}.hex / ${target}.bin and print size"
    VERBATIM
  )
endfunction()
