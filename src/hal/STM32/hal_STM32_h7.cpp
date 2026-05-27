/*==========================================================================================
hal_STM32_h7.cpp - H7-specific setup

stm32duino's variant for H7 boards starts the chip at a conservative clock and leaves
D-cache / I-cache off by default for safety with arduino libraries that don't honour
cache maintenance. madflight uses DMA-driven I2C/SPI in optional Stage 3/4 builds
which would require explicit cache maintenance (SCB_CleanDCache_by_Addr /
SCB_InvalidateDCache_by_Addr) around DMA buffers — until that's wired up everywhere
we leave caches OFF on H7. The 480 MHz core is still plenty fast for the flight loop.

Bring this file into the build only on H7 targets. It currently is a placeholder so
future Stage-2/3 work has an obvious home and the build links it without #ifdefs in
the main hal_STM32.cpp.
===========================================================================================*/

#if defined(ARDUINO_ARCH_STM32) && defined(MF_STM32_H7)

#include <Arduino.h>
#include "../mf_log.h"

#define TAG "h7"

// Disable D-cache for now to keep sync Wire/SPI safe across cached SRAM regions.
// Re-enable once MF_I2C_STM32 / MF_SPI_STM32 (Stage 3/4) honour cache maintenance.
__attribute__((constructor(101)))
static void mf_h7_cache_setup(void) {
  #if defined(__DCACHE_PRESENT) && (__DCACHE_PRESENT == 1U)
    SCB_DisableDCache();
  #endif
  #if defined(__ICACHE_PRESENT) && (__ICACHE_PRESENT == 1U)
    SCB_EnableICache();
  #endif
}

void hal_h7_report_clocks() {
  MF_LOGI(TAG, "SYSCLK=%lu HCLK=%lu PCLK1=%lu PCLK2=%lu",
          (unsigned long)HAL_RCC_GetSysClockFreq(),
          (unsigned long)HAL_RCC_GetHCLKFreq(),
          (unsigned long)HAL_RCC_GetPCLK1Freq(),
          (unsigned long)HAL_RCC_GetPCLK2Freq());
}

#endif // ARDUINO_ARCH_STM32 && MF_STM32_H7
