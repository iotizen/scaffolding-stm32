# Toolchain file untuk firmware bare-metal STM32F1 (Cortex-M3)
# Dipakai lewat CMakePresets.json di root monorepo.

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

set(ARM_TOOLCHAIN_PREFIX arm-none-eabi)

find_program(CMAKE_C_COMPILER NAMES ${ARM_TOOLCHAIN_PREFIX}-gcc REQUIRED)
find_program(CMAKE_CXX_COMPILER NAMES ${ARM_TOOLCHAIN_PREFIX}-g++ REQUIRED)
find_program(CMAKE_ASM_COMPILER NAMES ${ARM_TOOLCHAIN_PREFIX}-gcc REQUIRED)
find_program(CMAKE_OBJCOPY NAMES ${ARM_TOOLCHAIN_PREFIX}-objcopy REQUIRED)
find_program(CMAKE_SIZE NAMES ${ARM_TOOLCHAIN_PREFIX}-size REQUIRED)

set(CMAKE_C_FLAGS_INIT "-mcpu=cortex-m3 -mthumb -ffunction-sections -fdata-sections -Wall -Wextra")
# C++ dipakai app yang memakai library C++ (mis. @stm32/mfrc522). Tanpa
# exception/RTTI/static-init guard: bare-metal, tidak butuh runtime libstdc++.
set(CMAKE_CXX_FLAGS_INIT "-mcpu=cortex-m3 -mthumb -ffunction-sections -fdata-sections -Wall -Wextra -fno-exceptions -fno-rtti -fno-threadsafe-statics")
set(CMAKE_ASM_FLAGS_INIT "-mcpu=cortex-m3 -mthumb")
set(CMAKE_EXE_LINKER_FLAGS_INIT "--specs=nano.specs --specs=nosys.specs -Wl,--gc-sections -Wl,--no-warn-rwx-segments")

# Jangan cari program/host library di target root
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
