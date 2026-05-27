/*==========================================================================================
mf_log.cpp - madflight unified logging - non-ESP32 implementation

On ESP32 the macros in mf_log.h expand to native ESP_LOG* so this file is unused.
On STM32 / RP2040 / generic Arduino, the macros call into the functions defined here.
===========================================================================================*/

#if !(defined(ARDUINO_ARCH_ESP32) || defined(ESP_PLATFORM))

#include "mf_log.h"
#include <Arduino.h>
#include <stdarg.h>
#include <stdio.h>

// Modest stack buffer - keep below FreeRTOS task stack budget (we run on 512-word stacks)
#ifndef MF_LOG_LINE_MAX
  #define MF_LOG_LINE_MAX 192
#endif

extern "C" void mf_log_write(char lvl, const char *tag, const char *fmt, ...) {
  char buf[MF_LOG_LINE_MAX];
  // Prefix: "E (bbx) "
  int n = snprintf(buf, sizeof(buf), "%c (%s) ", lvl, tag ? tag : "");
  if (n < 0) return;
  if (n >= (int)sizeof(buf)) n = sizeof(buf) - 1;

  va_list ap;
  va_start(ap, fmt);
  int m = vsnprintf(buf + n, sizeof(buf) - n, fmt, ap);
  va_end(ap);
  if (m < 0) m = 0;
  int total = n + m;
  if (total >= (int)sizeof(buf)) total = sizeof(buf) - 1;

  // Always end with newline
  if (total == 0 || buf[total - 1] != '\n') {
    if (total < (int)sizeof(buf) - 1) {
      buf[total++] = '\n';
      buf[total] = '\0';
    } else {
      buf[sizeof(buf) - 2] = '\n';
      buf[sizeof(buf) - 1] = '\0';
    }
  }
  Serial.write((const uint8_t*)buf, strlen(buf));
}

extern "C" void mf_log_write_isr(char lvl, const char *tag, const char *fmt, ...) {
  // TODO: replace with lock-free ring buffer + background flusher task.
  // For now this is the same as mf_log_write but you should treat any use of
  // *_ISR variants as a temporary hack. Do not enable verbose ISR logging.
  char buf[MF_LOG_LINE_MAX];
  int n = snprintf(buf, sizeof(buf), "%c (%s) ", lvl, tag ? tag : "");
  if (n < 0) return;
  if (n >= (int)sizeof(buf)) n = sizeof(buf) - 1;
  va_list ap;
  va_start(ap, fmt);
  int m = vsnprintf(buf + n, sizeof(buf) - n, fmt, ap);
  va_end(ap);
  if (m < 0) m = 0;
  int total = n + m;
  if (total >= (int)sizeof(buf)) total = sizeof(buf) - 1;
  if (total == 0 || buf[total - 1] != '\n') {
    if (total < (int)sizeof(buf) - 1) {
      buf[total++] = '\n';
      buf[total] = '\0';
    } else {
      buf[sizeof(buf) - 2] = '\n';
      buf[sizeof(buf) - 1] = '\0';
    }
  }
  Serial.write((const uint8_t*)buf, strlen(buf));
}

#endif // !ESP32
