/*==========================================================================================
BatGizmoADC_DMA_STM32.cpp - implementation

Sets up ADC1 in scan mode with 2 channels (V, I), DMA circular into a buffer. Update()
reads the latest two values, applies calibration, and integrates mAh/Wh.
===========================================================================================*/

#if defined(ARDUINO_ARCH_STM32) && defined(MF_STM32_BAT_ADC_DMA) && (MF_STM32_BAT_ADC_DMA == 1)

#include "BatGizmoADC_DMA_STM32.h"
#include "../hal/mf_log.h"
#include "../hal/STM32/mf_dma.h"

#define TAG "bat"

// Two-channel circular buffer, oversample 8x then average for noise
#define BAT_ADC_OVERSAMPLE 8

static MF_DMA_BUFFER uint16_t s_adc_buf[2 * BAT_ADC_OVERSAMPLE];
static ADC_HandleTypeDef       s_adc;
static volatile bool           s_adc_running = false;

static uint32_t pin_to_adc_channel(int pin) {
  PinName pn = digitalPinToPinName(pin);
  uint32_t f = pinmap_function(pn, PinMap_ADC);
  return STM_PIN_CHANNEL(f);
}

BatGizmoADC_DMA_STM32::BatGizmoADC_DMA_STM32(Bat *bat) {
  this->config = &(bat->config);
  this->state  = (BatState*)bat;
  interval_us  = 1000000 / config->sample_rate;
  state->i   = 0;
  state->v   = 0;
  state->mah = 0;
  state->wh  = 0;
  state->ts  = micros();

  if(config->adc_pin_v < 0 || config->adc_pin_i < 0) {
    MF_LOGW(TAG, "ADC DMA needs both V and I pins; falling back to single-shot reads");
    if(config->adc_pin_v >= 0) pinMode(config->adc_pin_v, INPUT);
    if(config->adc_pin_i >= 0) pinMode(config->adc_pin_i, INPUT);
    analogReadResolution(16);
    return;
  }

  // Force stm32duino to map the pins to ADC1 (one-time analogRead each)
  pinMode(config->adc_pin_v, INPUT_ANALOG);
  pinMode(config->adc_pin_i, INPUT_ANALOG);
  analogReadResolution(12);
  (void)analogRead(config->adc_pin_v);
  (void)analogRead(config->adc_pin_i);

  // Configure ADC1 in scan mode, continuous, DMA circular
  __HAL_RCC_ADC1_CLK_ENABLE();
  #if defined(MF_STM32_H7)
    __HAL_RCC_ADC12_CLK_ENABLE();
  #endif

  s_adc.Instance                   = ADC1;
  s_adc.Init.ClockPrescaler        = ADC_CLOCK_SYNC_PCLK_DIV4;
  s_adc.Init.Resolution            = ADC_RESOLUTION_12B;
  s_adc.Init.ScanConvMode          = ENABLE;
  s_adc.Init.ContinuousConvMode    = ENABLE;
  s_adc.Init.DiscontinuousConvMode = DISABLE;
  s_adc.Init.NbrOfConversion       = 2;
  s_adc.Init.DMAContinuousRequests = ENABLE;
  s_adc.Init.EOCSelection          = ADC_EOC_SEQ_CONV;
  s_adc.Init.ExternalTrigConv      = ADC_SOFTWARE_START;

  if(HAL_ADC_Init(&s_adc) != HAL_OK) {
    MF_LOGE(TAG, "HAL_ADC_Init failed");
    return;
  }

  ADC_ChannelConfTypeDef ch = {};
  ch.Channel      = pin_to_adc_channel(config->adc_pin_v);
  ch.Rank         = 1;
  #if defined(MF_STM32_H7)
    ch.SamplingTime = ADC_SAMPLETIME_64CYCLES_5;
  #else
    ch.SamplingTime = ADC_SAMPLETIME_56CYCLES;
  #endif
  HAL_ADC_ConfigChannel(&s_adc, &ch);
  ch.Channel = pin_to_adc_channel(config->adc_pin_i);
  ch.Rank    = 2;
  HAL_ADC_ConfigChannel(&s_adc, &ch);

  // Note: HAL_ADC_MspInit (DMA handle wiring) must be provided by board-support
  // code or pulled in via stm32duino's HAL_ADC_MspInit which only wires polling.
  // For now, start DMA - if MspInit didn't link a DMA stream, HAL returns error
  // and we fall back to analogRead in update().
  if(HAL_ADC_Start_DMA(&s_adc, (uint32_t*)s_adc_buf, 2 * BAT_ADC_OVERSAMPLE) == HAL_OK) {
    s_adc_running = true;
    MF_LOGI(TAG, "ADC DMA scan started (V pin %d, I pin %d)",
            config->adc_pin_v, config->adc_pin_i);
  } else {
    MF_LOGW(TAG, "HAL_ADC_Start_DMA failed - using polled analogRead");
  }
}

bool BatGizmoADC_DMA_STM32::update() {
  uint32_t now = micros();
  if(now - state->ts < interval_us) return false;
  uint32_t dt = now - state->ts;
  float dt_h = dt / 3600e6f;

  if(s_adc_running) {
    // average across oversamples
    MF_DMA_CACHE_INVALIDATE(s_adc_buf, sizeof(s_adc_buf));
    uint32_t sv = 0, si = 0;
    for(int k = 0; k < BAT_ADC_OVERSAMPLE; k++) {
      sv += s_adc_buf[2*k + 0];
      si += s_adc_buf[2*k + 1];
    }
    // raw is 12-bit; scale ×16 to match the 16-bit cal that the old driver used
    state->v = config->adc_cal_v * ((sv * 16) / BAT_ADC_OVERSAMPLE);
    state->i = config->adc_cal_i * ((si * 16) / BAT_ADC_OVERSAMPLE);
  } else {
    if(config->adc_pin_v >= 0) state->v = config->adc_cal_v * analogRead(config->adc_pin_v);
    if(config->adc_pin_i >= 0) state->i = config->adc_cal_i * analogRead(config->adc_pin_i);
  }

  state->w   = state->v * state->i;
  state->mah += state->i * dt_h * 1000;
  state->wh  += state->w * dt_h;
  state->ts  = now;
  return true;
}

#endif // ARDUINO_ARCH_STM32 && MF_STM32_BAT_ADC_DMA
