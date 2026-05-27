/*==========================================================================================
MF_I2C_STM32.h - non-blocking I2C transceive helpers for madflight on STM32

Used by drivers (barometer, magnetometer, INA22x battery) to yield CPU during long
I2C transfers instead of busy-spinning. Wraps stm32duino's TwoWire for peripheral
init then calls HAL_I2C_*_IT/DMA with a FreeRTOS binary semaphore.

Build flags:
  -DMF_STM32_I2C_DMA=1   enable IT/DMA path (otherwise falls back to TwoWire polled)

The actual MF_I2C bus object exposed via hal_get_i2c_bus() can stay an
MF_I2CPtrWrapper<TwoWire*>; this module just offers fast non-blocking
register-block reads via hal_i2c_readreg_stm32() for hot-path drivers.

Caveats:
  - F4 I2C IP v1 has a known repeated-start errata; use polled fallback for that
    pattern if you see lockups (the helper falls back automatically on HAL_BUSY).
  - F7/H7 I2C IP v2 is clean.
===========================================================================================*/
#pragma once

#if defined(ARDUINO_ARCH_STM32)

#include <Arduino.h>
#include <Wire.h>
#include "mf_dma.h"

// Non-blocking read of `len` bytes from `reg` of slave `adr` on `wire`.
// Returns true on success.
bool hal_i2c_readreg_stm32(TwoWire *wire, uint8_t adr, uint8_t reg,
                           uint8_t *buf, uint32_t len,
                           uint32_t timeout_ms = 10);

// Non-blocking write of `len` bytes to `reg` of slave `adr` on `wire`.
bool hal_i2c_writereg_stm32(TwoWire *wire, uint8_t adr, uint8_t reg,
                            const uint8_t *buf, uint32_t len,
                            uint32_t timeout_ms = 10);

#endif // ARDUINO_ARCH_STM32
