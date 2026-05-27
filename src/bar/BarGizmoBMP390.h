#pragma once

#include "bar.h"
#include "../hal/MF_I2C.h"
#include "../hal/mf_log.h"
#include "bmp3/bmp3.h"

class BarGizmoBMP390: public BarGizmo {
protected:
  bfs::Bmp3 bmp;
public:
  const char* name() override {return "BMP390";}
  BarGizmoBMP390(MF_I2C *i2c, int8_t i2c_adr, uint32_t sample_rate) {
    if(i2c_adr==0) i2c_adr = 0x77; //BMP390 is 0x76 or 0x77
    bmp.Config(i2c, (bfs::Bmp3::I2cAddr)i2c_adr);
    if (!bmp.Begin()) {
      MF_LOGE("bar", "BMP390/BMP388 not found at 0x%02X", i2c_adr);
      return;
    }

    bmp.ConfigFilterCoef(bfs::Bmp3::FILTER_COEF_OFF);

    const char *osMode;
    //set equal or next higher sample rate
    if(sample_rate > 100) {
      bmp.ConfigOsMode(bfs::Bmp3::OS_MODE_PRES_1X_TEMP_1X);
      osMode = "PRES_1X_TEMP_1X";
    }else if(sample_rate > 50) {
      bmp.ConfigOsMode(bfs::Bmp3::OS_MODE_PRES_2X_TEMP_1X);
      osMode = "OS_MODE_PRES_2X_TEMP_1X";
    }else if(sample_rate > 25) {
      bmp.ConfigOsMode(bfs::Bmp3::OS_MODE_PRES_8X_TEMP_1X);
      osMode = "OS_MODE_PRES_8X_TEMP_1X";
    }else if(sample_rate > 12) {
      bmp.ConfigOsMode(bfs::Bmp3::OS_MODE_PRES_16X_TEMP_2X);
      osMode = "OS_MODE_PRES_16X_TEMP_2X";
    }else {
      bmp.ConfigOsMode(bfs::Bmp3::OS_MODE_PRES_32X_TEMP_2X); //12.5Hz
      osMode = "OS_MODE_PRES_32X_TEMP_2X";
    }
    MF_LOGI("bar", "BMP390/BMP388 I2C_ADR=0x%02X %s", i2c_adr, osMode);
  }

  bool update (float *press, float *temp) override {
    if (!bmp.Read()) return false;
    *press = bmp.pres_pa();
    *temp = bmp.die_temp_c();
    return true;
  }
};
