#include "../../mf_log.h"

class Dshot {
public:
  bool setup( int* pins, uint8_t cnt, int freq_khz = 300) {
    (void) pins;
    (void) cnt;
    (void) freq_khz;
    MF_LOGE("out", "Dshot not implemented");
    return false;
  }

  void set_throttle( uint16_t* throttle) {
    (void) throttle;
  }
};
