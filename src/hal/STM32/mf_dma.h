/*==========================================================================================
mf_dma.h - DMA buffer attributes for madflight STM32 targets

Place DMA buffers in cache-coherent memory on chips with D-cache (H7), and align them
to a cache-line boundary so SCB_CleanDCache_by_Addr/SCB_InvalidateDCache_by_Addr operate
on the intended bytes only.

Usage:
  static MF_DMA_BUFFER uint8_t rx_buf[64];   // safe for DMA from anywhere
  static MF_DMA_BUFFER uint8_t tx_buf[64];

H7 details:
  Default placement: still goes to DTCM/AXI SRAM (cached). The MF_DMA_CACHE_CLEAN /
  MF_DMA_CACHE_INVALIDATE macros below must wrap every DMA transfer on H7.

  For zero-overhead DMA you can route .dma_buffer to D3 SRAM4 (non-cacheable, MPU
  default attribute). Add to the linker script:

      .dma_buffer (NOLOAD) : ALIGN(32) {
          *(.dma_buffer*)
      } > RAM_D3

  Then build with -DMF_DMA_BUFFER_SECTION=\".dma_buffer\" and the macro will place
  buffers there instead of generic SRAM.

F4/F7 have no D-cache, so MF_DMA_CACHE_* are no-ops there.
===========================================================================================*/
#pragma once

#include <stdint.h>

#if defined(ARDUINO_ARCH_STM32)
  #include <Arduino.h>

  // Optional explicit linker section (off by default — keep buffers in regular SRAM)
  #if defined(MF_DMA_BUFFER_SECTION)
    #define MF_DMA_SECTION_ATTR __attribute__((section(MF_DMA_BUFFER_SECTION)))
  #else
    #define MF_DMA_SECTION_ATTR
  #endif

  // 32-byte align so cache-line ops don't touch neighbouring data on H7
  #define MF_DMA_BUFFER MF_DMA_SECTION_ATTR __attribute__((aligned(32)))

  #if defined(MF_STM32_H7) && defined(__DCACHE_PRESENT) && (__DCACHE_PRESENT == 1U)
    // Round len up to a multiple of 32 (cache line size) for safety
    static inline void mf_dma_cache_clean(const void *addr, uint32_t len) {
      uint32_t a = (uint32_t)addr & ~(uint32_t)31;
      uint32_t end = ((uint32_t)addr + len + 31) & ~(uint32_t)31;
      SCB_CleanDCache_by_Addr((uint32_t*)a, end - a);
    }
    static inline void mf_dma_cache_invalidate(void *addr, uint32_t len) {
      uint32_t a = (uint32_t)addr & ~(uint32_t)31;
      uint32_t end = ((uint32_t)addr + len + 31) & ~(uint32_t)31;
      SCB_InvalidateDCache_by_Addr((uint32_t*)a, end - a);
    }
    #define MF_DMA_CACHE_CLEAN(addr, len)      mf_dma_cache_clean((addr), (len))
    #define MF_DMA_CACHE_INVALIDATE(addr, len) mf_dma_cache_invalidate((addr), (len))
  #else
    #define MF_DMA_CACHE_CLEAN(addr, len)      ((void)0)
    #define MF_DMA_CACHE_INVALIDATE(addr, len) ((void)0)
  #endif

#else
  // Non-STM32: macros collapse to nothing
  #define MF_DMA_BUFFER
  #define MF_DMA_CACHE_CLEAN(addr, len)      ((void)0)
  #define MF_DMA_CACHE_INVALIDATE(addr, len) ((void)0)
#endif
