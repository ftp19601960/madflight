/*==========================================================================================
MF_SPI_STM32.cpp - implementation
===========================================================================================*/
#if defined(ARDUINO_ARCH_STM32)

#include "MF_SPI_STM32.h"
#include "../mf_log.h"
#include <STM32FreeRTOS.h>

#define TAG "spi"

#if defined(MF_STM32_SPI_DMA) && (MF_STM32_SPI_DMA == 1)

// One semaphore per SPI peripheral. stm32duino exposes max 6 SPI instances on H7.
static SemaphoreHandle_t s_spi_sem[6] = {};
static volatile uint8_t s_spi_err[6] = {};

static int spi_index(SPI_HandleTypeDef *h) {
  #ifdef SPI1
    if(h->Instance == SPI1) return 0;
  #endif
  #ifdef SPI2
    if(h->Instance == SPI2) return 1;
  #endif
  #ifdef SPI3
    if(h->Instance == SPI3) return 2;
  #endif
  #ifdef SPI4
    if(h->Instance == SPI4) return 3;
  #endif
  #ifdef SPI5
    if(h->Instance == SPI5) return 4;
  #endif
  #ifdef SPI6
    if(h->Instance == SPI6) return 5;
  #endif
  return -1;
}

static void spi_sem_init(int i) {
  if(i < 0 || i >= 6) return;
  if(!s_spi_sem[i]) {
    s_spi_sem[i] = xSemaphoreCreateBinary();
  }
}

// HAL weak callback overrides - fired from SPI ISR
extern "C" void HAL_SPI_TxRxCpltCallback(SPI_HandleTypeDef *h) {
  int i = spi_index(h);
  if(i < 0 || !s_spi_sem[i]) return;
  BaseType_t woken = pdFALSE;
  s_spi_err[i] = 0;
  xSemaphoreGiveFromISR(s_spi_sem[i], &woken);
  portYIELD_FROM_ISR(woken);
}

extern "C" void HAL_SPI_ErrorCallback(SPI_HandleTypeDef *h) {
  int i = spi_index(h);
  if(i < 0 || !s_spi_sem[i]) return;
  BaseType_t woken = pdFALSE;
  s_spi_err[i] = 1;
  xSemaphoreGiveFromISR(s_spi_sem[i], &woken);
  portYIELD_FROM_ISR(woken);
}

#endif // MF_STM32_SPI_DMA

bool hal_spi_transceive_stm32(SPIClass *spi, int cs_pin,
                              const uint8_t *tx, uint8_t *rx, uint32_t len,
                              uint32_t timeout_ms)
{
  if(!spi || len == 0) return false;

#if defined(MF_STM32_SPI_DMA) && (MF_STM32_SPI_DMA == 1)
  // Pull SPI handle from stm32duino. Recent stm32duino versions expose getHandle().
  // If your stm32duino is older and lacks it, define MF_STM32_SPI_DMA=0.
  SPI_HandleTypeDef *h = spi->getHandle();
  if(!h) {
    MF_LOGE(TAG, "SPI handle unavailable, falling back to polled");
  } else {
    int idx = spi_index(h);
    spi_sem_init(idx);

    // H7 D-cache maintenance for TX buffer, invalidate before RX
    MF_DMA_CACHE_CLEAN(tx, len);

    if(cs_pin >= 0) digitalWrite(cs_pin, LOW);

    HAL_StatusTypeDef st;
    // Prefer DMA if streams configured (HAL_SPI_Init must have linked hdmatx/hdmarx)
    if(h->hdmatx && h->hdmarx) {
      st = HAL_SPI_TransmitReceive_DMA(h, (uint8_t*)tx, rx, (uint16_t)len);
    } else {
      st = HAL_SPI_TransmitReceive_IT(h, (uint8_t*)tx, rx, (uint16_t)len);
    }

    if(st != HAL_OK) {
      if(cs_pin >= 0) digitalWrite(cs_pin, HIGH);
      MF_LOGE(TAG, "HAL_SPI start failed st=%d", (int)st);
      return false;
    }

    // Wait with FreeRTOS yield (NOT busy-spin)
    bool ok = (xSemaphoreTake(s_spi_sem[idx], pdMS_TO_TICKS(timeout_ms)) == pdTRUE)
              && (s_spi_err[idx] == 0);

    if(cs_pin >= 0) digitalWrite(cs_pin, HIGH);

    MF_DMA_CACHE_INVALIDATE(rx, len);

    if(!ok) {
      MF_LOGW(TAG, "SPI transfer timeout/err (%lu B)", (unsigned long)len);
      HAL_SPI_Abort(h);
    }
    return ok;
  }
#endif

  // ----- Fallback: polled SPIClass::transfer -----
  if(cs_pin >= 0) digitalWrite(cs_pin, LOW);
  for(uint32_t i = 0; i < len; i++) {
    uint8_t b = spi->transfer(tx ? tx[i] : 0xFF);
    if(rx) rx[i] = b;
  }
  if(cs_pin >= 0) digitalWrite(cs_pin, HIGH);
  return true;
}

#endif // ARDUINO_ARCH_STM32
