/*==========================================================================================
BatGizmoADC_DMA_STM32.h - DMA scan ADC for battery V+I on STM32 (optional)

Enable with -DMF_STM32_BAT_ADC_DMA=1. Uses HAL_ADC_Start_DMA with a circular buffer
sampling V and I in regular scan mode (rank 1 = V, rank 2 = I). Avoids the analogRead()
overhead (~30us per call on F4) and lets the flight loop read latest values from RAM.

Falls back to plain BatGizmoADC (analogRead) when disabled.

NOTE: This is a scaffold. The peripheral wiring (ADC1 channels for the V/I pins, clock,
GPIO analog mode) still relies on stm32duino's analogRead() having been called once to
initialise PINMAP. For full bare-metal init, override hal_bat_adc_dma_init() in your
board file.
===========================================================================================*/
#pragma once

#if defined(ARDUINO_ARCH_STM32) && defined(MF_STM32_BAT_ADC_DMA) && (MF_STM32_BAT_ADC_DMA == 1)

#include "bat.h"

class BatGizmoADC_DMA_STM32 : public BatGizmo {
  public:
    BatConfig *config;
    BatState  *state;
    uint32_t  interval_us = 10000;

    BatGizmoADC_DMA_STM32(Bat *bat);
    bool update() override;
};

#endif
