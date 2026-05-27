#include "DshotParallel.h"
#include "../../mf_log.h"

class Dshot {
private:
  DshotParallel dshot_impl;
public:
  bool setup( int* pins, uint8_t cnt, int freq_khz = 300) {
    //check pins
    for(int i = 0; i < cnt - 1; i++) {
      if(pins[i] + 1 != pins[i + 1]) {
        MF_LOGE("out", "dshot pins should be sequential");
        return false;
      }
    }

    if(!dshot_impl.begin(pins[0], cnt, freq_khz)) {
      MF_LOGE("out", "dshot init failed");
      return false;
    }
    return true;
  }

  void set_throttle( uint16_t* throttle) {
    dshot_impl.set_throttle(throttle);
  }
};
