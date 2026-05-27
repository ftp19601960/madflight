/*==========================================================================================
MF_I2C_STM32.cpp - implementation
===========================================================================================*/
#if defined(ARDUINO_ARCH_STM32)

#include "MF_I2C_STM32.h"
#include "../mf_log.h"
#include <STM32FreeRTOS.h>

#define TAG "i2c"

#if defined(MF_STM32_I2C_DMA) && (MF_STM32_I2C_DMA == 1)

// Up to 4 I2C peripherals on H7
static SemaphoreHandle_t s_i2c_sem[4] = {};
static volatile uint8_t  s_i2c_err[4] = {};

static int i2c_index(I2C_HandleTypeDef *h) {
  #ifdef I2C1
    if(h->Instance == I2C1) return 0;
  #endif
  #ifdef I2C2
    if(h->Instance == I2C2) return 1;
  #endif
  #ifdef I2C3
    if(h->Instance == I2C3) return 2;
  #endif
  #ifdef I2C4
    if(h->Instance == I2C4) return 3;
  #endif
  return -1;
}

static void i2c_sem_init(int i) {
  if(i < 0 || i >= 4) return;
  if(!s_i2c_sem[i]) {
    s_i2c_sem[i] = xSemaphoreCreateBinary();
  }
}

extern "C" void HAL_I2C_MasterTxCpltCallback(I2C_HandleTypeDef *h) {
  int i = i2c_index(h);
  if(i < 0 || !s_i2c_sem[i]) return;
  BaseType_t woken = pdFALSE;
  s_i2c_err[i] = 0;
  xSemaphoreGiveFromISR(s_i2c_sem[i], &woken);
  portYIELD_FROM_ISR(woken);
}

extern "C" void HAL_I2C_MasterRxCpltCallback(I2C_HandleTypeDef *h) {
  int i = i2c_index(h);
  if(i < 0 || !s_i2c_sem[i]) return;
  BaseType_t woken = pdFALSE;
  s_i2c_err[i] = 0;
  xSemaphoreGiveFromISR(s_i2c_sem[i], &woken);
  portYIELD_FROM_ISR(woken);
}

extern "C" void HAL_I2C_MemTxCpltCallback(I2C_HandleTypeDef *h) {
  int i = i2c_index(h);
  if(i < 0 || !s_i2c_sem[i]) return;
  BaseType_t woken = pdFALSE;
  s_i2c_err[i] = 0;
  xSemaphoreGiveFromISR(s_i2c_sem[i], &woken);
  portYIELD_FROM_ISR(woken);
}

extern "C" void HAL_I2C_MemRxCpltCallback(I2C_HandleTypeDef *h) {
  int i = i2c_index(h);
  if(i < 0 || !s_i2c_sem[i]) return;
  BaseType_t woken = pdFALSE;
  s_i2c_err[i] = 0;
  xSemaphoreGiveFromISR(s_i2c_sem[i], &woken);
  portYIELD_FROM_ISR(woken);
}

extern "C" void HAL_I2C_ErrorCallback(I2C_HandleTypeDef *h) {
  int i = i2c_index(h);
  if(i < 0 || !s_i2c_sem[i]) return;
  BaseType_t woken = pdFALSE;
  s_i2c_err[i] = 1;
  xSemaphoreGiveFromISR(s_i2c_sem[i], &woken);
  portYIELD_FROM_ISR(woken);
}

// Get HAL handle from stm32duino TwoWire. Requires a recent version that exposes
// getHandle(). If your version lacks it, set MF_STM32_I2C_DMA=0 and rebuild.
static I2C_HandleTypeDef* twi_handle(TwoWire *w) {
  if(!w) return nullptr;
  return w->getHandle();
}

#endif // MF_STM32_I2C_DMA

bool hal_i2c_readreg_stm32(TwoWire *wire, uint8_t adr, uint8_t reg,
                           uint8_t *buf, uint32_t len, uint32_t timeout_ms)
{
  if(!wire || !buf || len == 0) return false;

#if defined(MF_STM32_I2C_DMA) && (MF_STM32_I2C_DMA == 1)
  I2C_HandleTypeDef *h = twi_handle(wire);
  if(h) {
    int idx = i2c_index(h);
    i2c_sem_init(idx);

    HAL_StatusTypeDef st;
    if(h->hdmarx) {
      st = HAL_I2C_Mem_Read_DMA(h, (uint16_t)(adr << 1), reg, I2C_MEMADD_SIZE_8BIT,
                                buf, (uint16_t)len);
    } else {
      st = HAL_I2C_Mem_Read_IT(h, (uint16_t)(adr << 1), reg, I2C_MEMADD_SIZE_8BIT,
                               buf, (uint16_t)len);
    }
    if(st == HAL_OK) {
      bool ok = (xSemaphoreTake(s_i2c_sem[idx], pdMS_TO_TICKS(timeout_ms)) == pdTRUE)
                && (s_i2c_err[idx] == 0);
      MF_DMA_CACHE_INVALIDATE(buf, len);
      if(!ok) {
        MF_LOGW(TAG, "i2c read timeout adr=0x%02X reg=0x%02X", adr, reg);
        HAL_I2C_Master_Abort_IT(h, (uint16_t)(adr << 1));
      }
      return ok;
    }
    // fall through to polled on HAL_BUSY (e.g. F4 errata) or HAL_ERROR
    MF_LOGW(TAG, "HAL_I2C_Mem_Read fallback st=%d", (int)st);
  }
#endif

  // ----- Fallback: polled Wire -----
  wire->beginTransmission(adr);
  wire->write(reg);
  if(wire->endTransmission(false) != 0) return false;
  uint32_t got = wire->requestFrom(adr, (uint8_t)len);
  if(got != len) return false;
  for(uint32_t i = 0; i < len; i++) buf[i] = wire->read();
  return true;
}

bool hal_i2c_writereg_stm32(TwoWire *wire, uint8_t adr, uint8_t reg,
                            const uint8_t *buf, uint32_t len, uint32_t timeout_ms)
{
  if(!wire) return false;

#if defined(MF_STM32_I2C_DMA) && (MF_STM32_I2C_DMA == 1)
  I2C_HandleTypeDef *h = twi_handle(wire);
  if(h) {
    int idx = i2c_index(h);
    i2c_sem_init(idx);

    MF_DMA_CACHE_CLEAN(buf, len);

    HAL_StatusTypeDef st;
    if(h->hdmatx) {
      st = HAL_I2C_Mem_Write_DMA(h, (uint16_t)(adr << 1), reg, I2C_MEMADD_SIZE_8BIT,
                                 (uint8_t*)buf, (uint16_t)len);
    } else {
      st = HAL_I2C_Mem_Write_IT(h, (uint16_t)(adr << 1), reg, I2C_MEMADD_SIZE_8BIT,
                                (uint8_t*)buf, (uint16_t)len);
    }
    if(st == HAL_OK) {
      bool ok = (xSemaphoreTake(s_i2c_sem[idx], pdMS_TO_TICKS(timeout_ms)) == pdTRUE)
                && (s_i2c_err[idx] == 0);
      if(!ok) {
        MF_LOGW(TAG, "i2c write timeout adr=0x%02X reg=0x%02X", adr, reg);
        HAL_I2C_Master_Abort_IT(h, (uint16_t)(adr << 1));
      }
      return ok;
    }
    MF_LOGW(TAG, "HAL_I2C_Mem_Write fallback st=%d", (int)st);
  }
#endif

  // ----- Fallback: polled Wire -----
  wire->beginTransmission(adr);
  wire->write(reg);
  if(buf && len > 0) wire->write(buf, len);
  return wire->endTransmission() == 0;
}

#endif // ARDUINO_ARCH_STM32
