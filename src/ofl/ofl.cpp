/*==========================================================================================
MIT License

Copyright (c) 2025 https://madflight.com

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
===========================================================================================*/

#define MF_MOD "OFL"

#include "../madflight_features.h"
#include <Arduino.h> //Serial
#include "ofl.h"

//the gizmos
#if MF_OFL_ENABLE_PMW3901
  #include "OflGizmoPMW3901.h" //SPI
#endif
#if MF_OFL_ENABLE_PMW3901U
  #include "OflGizmoPMW3901U.h" //UART
#endif

//create global module instance
Ofl ofl;

int Ofl::setup() {
  cfg.printModule(MF_MOD);

  //create gizmo
  delete gizmo;
  switch(config.ofl_gizmo) {
    case Cfg::ofl_gizmo_enum::mf_NONE :
      gizmo = nullptr;
      break;
#if MF_OFL_ENABLE_PMW3901
    case Cfg::ofl_gizmo_enum::mf_PMW3901 :
      gizmo = OflGizmoPMW3901::create(&config, this);
      break;
#endif
#if MF_OFL_ENABLE_PMW3901U
    case Cfg::ofl_gizmo_enum::mf_PMW3901U :
      gizmo = OflGizmoPMW3901U::create(&config, this);
      break;
#endif
    default :
      MF_LOGE("ofl", "Selected ofl_gizmo (enum=%d) is not compiled in for this board", (int)config.ofl_gizmo);
      gizmo = nullptr;
      break;
  }

  //check gizmo
  if(!installed() && config.ofl_gizmo != Cfg::ofl_gizmo_enum::mf_NONE) {
    cfg.printModule(MF_MOD, CfgClass::printModuleMode::CFG_ERROR);
    return -1001;
  }

  //set calibration factor to one if not set by gizmo
  if(config.ofl_cal_rad == 0) {
    config.ofl_cal_rad = 1.0;
  }

  return 0;
}

bool Ofl::update() {
  runtimeTrace.start();
  bool updated = (gizmo != nullptr);
  updated = updated && gizmo->update();

  if(updated) {
    //rotate sensor axis to NE(D) frame
    float dxnew, dynew;
    switch(config.ofl_align) {
      case Cfg::ofl_align_enum::mf_NW:
        dxnew = dx_raw;
        dynew = -dy_raw;
        break;
      case Cfg::ofl_align_enum::mf_SW:
        dxnew = -dx_raw;
        dynew = -dy_raw;
        break;
      case Cfg::ofl_align_enum::mf_SE:
        dxnew = -dx_raw;
        dynew = dy_raw;
        break;
      case Cfg::ofl_align_enum::mf_ES:
        dxnew = -dy_raw;
        dynew = dx_raw;
        break;
      case Cfg::ofl_align_enum::mf_EN:
        dxnew = dy_raw;
        dynew = dx_raw;
        break;
      case Cfg::ofl_align_enum::mf_WS:
        dxnew = -dy_raw;
        dynew = -dx_raw;
        break;
      case Cfg::ofl_align_enum::mf_WN:
        dxnew = dy_raw;
        dynew = -dx_raw;
        break;
      default:
      case Cfg::ofl_align_enum::mf_NE:
        dxnew = dx_raw;
        dynew = dy_raw;
        break;
    }

    //convert from pixels to radians
    dx = dxnew * config.ofl_cal_rad;
    dy = dynew * config.ofl_cal_rad;
    x += dx;
    y += dy;
    update_ts = micros();
    update_cnt++;

    topic.publish(this);
  }

  runtimeTrace.stop(updated);
  return updated;
}

