// Scaffolding aplikasi STM32 baru: pnpm create:app <nama>

import fs from 'node:fs';
import path from 'node:path';
import { execSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';

const name = process.argv[2];
if (!name || !/^[a-z0-9][a-z0-9-]*$/.test(name)) {
  console.error('Usage: pnpm create:app <nama> (huruf kecil, angka, dash)');
  process.exit(1);
}

const rootDir = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const appDir = path.join(rootDir, 'apps', name);
if (fs.existsSync(appDir)) {
  console.error(`apps/${name} sudah ada.`);
  process.exit(1);
}

fs.mkdirSync(appDir, { recursive: true });
fs.mkdirSync(path.join(appDir, 'src'), { recursive: true });
fs.mkdirSync(path.join(appDir, 'include'), { recursive: true });
fs.writeFileSync(path.join(appDir, 'include/.gitkeep'), '');

const pkg = {
  name: `@stm32-app/${name}`,
  version: '0.1.0',
  private: true,
  description: `Aplikasi STM32F103C8T6: ${name}`,
  scripts: {
    build: 'node ../../scripts/sync-cmake-deps.mjs && cmake --preset default && cmake --build --preset default',
    clean: 'cmake --build --preset default --target clean',
    size: `arm-none-eabi-size build/${name}.elf`,
    flash: `openocd -f interface/stlink.cfg -f target/stm32f1x.cfg -c "program build/${name}.bin 0x08000000 verify reset exit"`
  },
  dependencies: {
    '@stm32/cmsis-core': 'workspace:*',
    '@stm32/device-stm32f1': 'workspace:*',
    '@stm32/drivers': 'workspace:*'
  }
};
fs.writeFileSync(path.join(appDir, 'package.json'), JSON.stringify(pkg, null, 2) + '\n');

const presets = {
  $schema: '../../cmake/schemas/CMakePresets.schema.json',
  version: 9,
  include: ['../../CMakePresets.json'],
  configurePresets: [
    {
      name: 'default',
      displayName: `STM32F103C8T6 (Blue Pill) - ${name}`,
      inherits: 'stm32-base'
    }
  ],
  buildPresets: [{ name: 'default', configurePreset: 'default' }]
};
fs.writeFileSync(path.join(appDir, 'CMakePresets.json'), JSON.stringify(presets, null, 2) + '\n');

const cmakeLists = `cmake_minimum_required(VERSION 3.20)

project(${name} LANGUAGES C ASM)

# deps.cmake di-generate pnpm dari dependency workspace (lihat scripts/)
include(\${CMAKE_CURRENT_SOURCE_DIR}/cmake/deps.cmake)

add_executable(${name} src/${name}.c)
target_include_directories(${name} PRIVATE \${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(${name} PRIVATE \${STM32_APP_LIBS})

include(\${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/stm32.cmake)
stm32_add_firmware(${name})
`;
fs.writeFileSync(path.join(appDir, 'CMakeLists.txt'), cmakeLists);

const mainC = `// ${name} - STM32F103C8T6 (Blue Pill)
#include "delay.h"
#include "gpio.h"
#include "rcc.h"

int main(void)
{
  /* 72 MHz dari HSE 8 MHz x PLL 9 - harus sebelum delay_init() */
  rcc_configure_system_clock(RCC_SYSCLK_PLL_72MHZ);
  delay_init();

  /* LED onboard PC13, aktif-low */
  gpio_clock_enable(GPIO_C);
  gpio_configure(GPIO_C, 13, GPIO_MODE_OUT_2MHZ, GPIO_CNF_PUSH_PULL);
  gpio_write(GPIO_C, 13, 1);

  for (;;) {
    gpio_toggle(GPIO_C, 13);
    delay_ms(500);
  }
}
`;
fs.writeFileSync(path.join(appDir, 'src', `${name}.c`), mainC);

console.log(`[create] apps/${name} dibuat. Menjalankan pnpm install + generate deps...`);
execSync('pnpm install', { cwd: rootDir, stdio: 'inherit', shell: true });
execSync(process.execPath, [path.join(rootDir, 'scripts/sync-cmake-deps.mjs')], {
  cwd: rootDir,
  stdio: 'inherit'
});
console.log(`\nSelesai. Jalankan: pnpm --filter @stm32-app/${name} build`);
