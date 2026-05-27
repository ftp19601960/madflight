/*==========================================================================================
mf_log.h - madflight unified logging

Style: ESP-IDF compatible levels (E/W/I/D/V) with a string tag.

  MF_LOGE("bbx", "flash erase failed: %d", err);   // 1 - error    (always on by default)
  MF_LOGW("bbx", "slow erase %u ms", t);           // 2 - warning
  MF_LOGI("bbx", "opened log %u", id);             // 3 - info     (default level cutoff)
  MF_LOGD("bbx", "sector %u write %u bytes", s,n); // 4 - debug    (off by default)
  MF_LOGV("i2c", "tx %02x %02x", a, b);            // 5 - verbose  (off by default)

  MF_LOGI_ISR("imu", "drdy");                      // ISR-safe (rate-limited, ring-buffer
                                                   //   on STM32/RP2040 - currently stub)

Compile-time level selection:
  -DMF_LOG_LEVEL=3   // 0=NONE 1=E 2=W 3=I 4=D 5=V   (default = 3)

Per-module compile-time override (define BEFORE including this header):
  #define MF_LOG_LOCAL_LEVEL MF_LOG_DEBUG
  #include "mf_log.h"

Sink:
  ESP32:           native ESP_LOG* (routes to UART/USB-CDC via esp_log)
  STM32/RP2040:    Serial.printf() on the default Arduino Serial
  Disabled levels: compile to ((void)0), zero code/flash cost
===========================================================================================*/
#pragma once

//------------------------------------------------------------------------------
// Level constants
//------------------------------------------------------------------------------
#define MF_LOG_NONE    0
#define MF_LOG_ERROR   1
#define MF_LOG_WARN    2
#define MF_LOG_INFO    3
#define MF_LOG_DEBUG   4
#define MF_LOG_VERBOSE 5

//------------------------------------------------------------------------------
// Default global level (override with -DMF_LOG_LEVEL=N)
//------------------------------------------------------------------------------
#ifndef MF_LOG_LEVEL
  #define MF_LOG_LEVEL MF_LOG_INFO
#endif

//------------------------------------------------------------------------------
// Per-file local level (define before #include "mf_log.h" to override)
//------------------------------------------------------------------------------
#ifndef MF_LOG_LOCAL_LEVEL
  #define MF_LOG_LOCAL_LEVEL MF_LOG_LEVEL
#endif

//==============================================================================
// ESP32 - wrap native ESP_LOG so existing IDF tooling (log buffer, colours, etc) works
//==============================================================================
#if defined(ARDUINO_ARCH_ESP32) || defined(ESP_PLATFORM)
  #include <esp_log.h>

  // ESP-IDF gates with CONFIG_LOG_MAXIMUM_LEVEL at compile time and esp_log_level_set
  // at runtime. We layer our own compile-time gate on top so MF_LOG_LEVEL truly removes
  // the call (otherwise ESP_LOG would still emit at INFO regardless).
  #if MF_LOG_LOCAL_LEVEL >= MF_LOG_ERROR
    #define MF_LOGE(tag, fmt, ...) ESP_LOGE(tag, fmt, ##__VA_ARGS__)
  #else
    #define MF_LOGE(tag, fmt, ...) ((void)0)
  #endif
  #if MF_LOG_LOCAL_LEVEL >= MF_LOG_WARN
    #define MF_LOGW(tag, fmt, ...) ESP_LOGW(tag, fmt, ##__VA_ARGS__)
  #else
    #define MF_LOGW(tag, fmt, ...) ((void)0)
  #endif
  #if MF_LOG_LOCAL_LEVEL >= MF_LOG_INFO
    #define MF_LOGI(tag, fmt, ...) ESP_LOGI(tag, fmt, ##__VA_ARGS__)
  #else
    #define MF_LOGI(tag, fmt, ...) ((void)0)
  #endif
  #if MF_LOG_LOCAL_LEVEL >= MF_LOG_DEBUG
    #define MF_LOGD(tag, fmt, ...) ESP_LOGD(tag, fmt, ##__VA_ARGS__)
  #else
    #define MF_LOGD(tag, fmt, ...) ((void)0)
  #endif
  #if MF_LOG_LOCAL_LEVEL >= MF_LOG_VERBOSE
    #define MF_LOGV(tag, fmt, ...) ESP_LOGV(tag, fmt, ##__VA_ARGS__)
  #else
    #define MF_LOGV(tag, fmt, ...) ((void)0)
  #endif

  // ESP_EARLY_LOG variants are ISR-safe on ESP-IDF (they use ets_printf)
  #if MF_LOG_LOCAL_LEVEL >= MF_LOG_ERROR
    #define MF_LOGE_ISR(tag, fmt, ...) ESP_EARLY_LOGE(tag, fmt, ##__VA_ARGS__)
    #define MF_LOGW_ISR(tag, fmt, ...) ESP_EARLY_LOGW(tag, fmt, ##__VA_ARGS__)
    #define MF_LOGI_ISR(tag, fmt, ...) ESP_EARLY_LOGI(tag, fmt, ##__VA_ARGS__)
    #define MF_LOGD_ISR(tag, fmt, ...) ESP_EARLY_LOGD(tag, fmt, ##__VA_ARGS__)
    #define MF_LOGV_ISR(tag, fmt, ...) ESP_EARLY_LOGV(tag, fmt, ##__VA_ARGS__)
  #else
    #define MF_LOGE_ISR(tag, fmt, ...) ((void)0)
    #define MF_LOGW_ISR(tag, fmt, ...) ((void)0)
    #define MF_LOGI_ISR(tag, fmt, ...) ((void)0)
    #define MF_LOGD_ISR(tag, fmt, ...) ((void)0)
    #define MF_LOGV_ISR(tag, fmt, ...) ((void)0)
  #endif

//==============================================================================
// STM32 / RP2040 / generic Arduino - emit via Serial.printf
//==============================================================================
#else
  #include <Arduino.h>

  #ifdef __cplusplus
  extern "C" {
  #endif

  // Implemented in mf_log.cpp.
  void mf_log_write(char lvl, const char *tag, const char *fmt, ...)
    __attribute__((format(printf, 3, 4)));

  // ISR-safe variant: currently routes to mf_log_write (which is NOT ISR-safe).
  // TODO: replace with lock-free ring buffer + background flusher task.
  void mf_log_write_isr(char lvl, const char *tag, const char *fmt, ...)
    __attribute__((format(printf, 3, 4)));

  #ifdef __cplusplus
  }
  #endif

  #if MF_LOG_LOCAL_LEVEL >= MF_LOG_ERROR
    #define MF_LOGE(tag, fmt, ...) mf_log_write('E', tag, fmt, ##__VA_ARGS__)
  #else
    #define MF_LOGE(tag, fmt, ...) ((void)0)
  #endif
  #if MF_LOG_LOCAL_LEVEL >= MF_LOG_WARN
    #define MF_LOGW(tag, fmt, ...) mf_log_write('W', tag, fmt, ##__VA_ARGS__)
  #else
    #define MF_LOGW(tag, fmt, ...) ((void)0)
  #endif
  #if MF_LOG_LOCAL_LEVEL >= MF_LOG_INFO
    #define MF_LOGI(tag, fmt, ...) mf_log_write('I', tag, fmt, ##__VA_ARGS__)
  #else
    #define MF_LOGI(tag, fmt, ...) ((void)0)
  #endif
  #if MF_LOG_LOCAL_LEVEL >= MF_LOG_DEBUG
    #define MF_LOGD(tag, fmt, ...) mf_log_write('D', tag, fmt, ##__VA_ARGS__)
  #else
    #define MF_LOGD(tag, fmt, ...) ((void)0)
  #endif
  #if MF_LOG_LOCAL_LEVEL >= MF_LOG_VERBOSE
    #define MF_LOGV(tag, fmt, ...) mf_log_write('V', tag, fmt, ##__VA_ARGS__)
  #else
    #define MF_LOGV(tag, fmt, ...) ((void)0)
  #endif

  #if MF_LOG_LOCAL_LEVEL >= MF_LOG_ERROR
    #define MF_LOGE_ISR(tag, fmt, ...) mf_log_write_isr('E', tag, fmt, ##__VA_ARGS__)
    #define MF_LOGW_ISR(tag, fmt, ...) mf_log_write_isr('W', tag, fmt, ##__VA_ARGS__)
    #define MF_LOGI_ISR(tag, fmt, ...) mf_log_write_isr('I', tag, fmt, ##__VA_ARGS__)
    #define MF_LOGD_ISR(tag, fmt, ...) mf_log_write_isr('D', tag, fmt, ##__VA_ARGS__)
    #define MF_LOGV_ISR(tag, fmt, ...) mf_log_write_isr('V', tag, fmt, ##__VA_ARGS__)
  #else
    #define MF_LOGE_ISR(tag, fmt, ...) ((void)0)
    #define MF_LOGW_ISR(tag, fmt, ...) ((void)0)
    #define MF_LOGI_ISR(tag, fmt, ...) ((void)0)
    #define MF_LOGD_ISR(tag, fmt, ...) ((void)0)
    #define MF_LOGV_ISR(tag, fmt, ...) ((void)0)
  #endif

#endif // ESP32 vs other

//------------------------------------------------------------------------------
// Convenience: dump a buffer in hex (debug aid)
//------------------------------------------------------------------------------
#if MF_LOG_LOCAL_LEVEL >= MF_LOG_DEBUG
  #define MF_LOG_BUFHEX(tag, buf, len) do {                       \
      const uint8_t *_b = (const uint8_t*)(buf);                  \
      for (size_t _i = 0; _i < (size_t)(len); _i++) {             \
        MF_LOGD(tag, "[%u]=0x%02X", (unsigned)_i, _b[_i]);        \
      }                                                            \
    } while (0)
#else
  #define MF_LOG_BUFHEX(tag, buf, len) ((void)0)
#endif
