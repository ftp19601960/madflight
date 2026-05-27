/*==========================================================================================
MF_SPI_STM32.h - non-blocking SPI transceive for madflight on STM32

Drop-in helper used by drivers (notably IMU) to yield CPU during long SPI bursts
instead of busy-spinning. Uses ST HAL DMA when available; falls back to interrupt-mode
+ FreeRTOS binary semaphore. The peripheral itself is still owned/initialised by
stm32duino's SPIClass — we only borrow its SPI_HandleTypeDef for the transfer call.

Build flags:
  -DMF_STM32_SPI_DMA=1   enable DMA path (otherwise falls back to SPIClass::transfer)

Typical use:
  uint8_t tx[7] = { reg | 0x80, 0,0,0,0,0,0 };
  MF_DMA_BUFFER uint8_t rx[7];
  hal_spi_transceive_stm32(SPI_PORT, cs_pin, tx, rx, sizeof(tx), 5);  // 5ms timeout

Notes:
  - Caller is responsible for asserting/de-asserting CS.
  - tx/rx may be the same buffer.
  - Both buffers should be MF_DMA_BUFFER-tagged on H7 for cache safety.
  - Falls back transparently to a polled SPIClass::transfer if DMA isn't configured
    for this SPI peripheral, so it is always safe to call.
===========================================================================================*/
#pragma once

#if defined(ARDUINO_ARCH_STM32)

#include <Arduino.h>
#include <SPI.h>
#include "mf_dma.h"

// Synchronous (from caller's POV) but RTOS-yielding SPI transceive.
// Returns true on success, false on timeout or HAL error.
bool hal_spi_transceive_stm32(SPIClass *spi, int cs_pin,
                              const uint8_t *tx, uint8_t *rx, uint32_t len,
                              uint32_t timeout_ms = 10);

#endif // ARDUINO_ARCH_STM32
