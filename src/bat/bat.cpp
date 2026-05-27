/*==========================================================================================
MIT License

Copyright (c) 2023-2025 https://madflight.com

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

#define MF_MOD "BAT"

#include "../madflight_features.h"
#include <Arduino.h> //Serial
#include "bat.h"
#if MF_BAT_ENABLE_ADC
  #include "BatGizmoADC.h"
#endif
#if MF_BAT_ENABLE_INA226
  #include "BatGizmoINA226.h"
#endif
#if MF_BAT_ENABLE_INA228
  #include "BatGizmoINA228.h"
#endif

//create global module instance
Bat bat;

int Bat::setup() {
  cfg.printModule(MF_MOD);

  //create gizmo
  delete gizmo;
  switch(config.gizmo) {
    case Cfg::bat_gizmo_enum::mf_NONE :
      gizmo = nullptr;
      break;
#if MF_BAT_ENABLE_ADC
    case Cfg::bat_gizmo_enum::mf_ADC :
      gizmo = new BatGizmoADC(this);
      break;
#endif
#if MF_BAT_ENABLE_INA226
    case Cfg::bat_gizmo_enum::mf_INA226 :
      if(config.i2c_bus) {
        gizmo = new BatGizmoINA226((BatState*)this, config.i2c_bus, config.i2c_adr, config.rshunt);
      }
      break;
#endif
#if MF_BAT_ENABLE_INA228
    case Cfg::bat_gizmo_enum::mf_INA228 :
      if(config.i2c_bus) {
        gizmo = new BatGizmoINA228((BatState*)this, config.i2c_bus, config.i2c_adr, config.rshunt);
      }
      break;
#endif
    default :
      MF_LOGE("bat", "Selected bat_gizmo (enum=%d) is not compiled in for this board", (int)config.gizmo);
      gizmo = nullptr;
      break;
  }

  //check gizmo
  if(!installed() && config.gizmo != Cfg::bat_gizmo_enum::mf_NONE) {
    cfg.printModule(MF_MOD, CfgClass::printModuleMode::CFG_ERROR);
    return -1001;
  }

  return 0;
}

bool Bat::update() {
  runtimeTrace.start();
  bool updated = (gizmo != nullptr);
  updated = updated && gizmo->update();

  if(updated) topic.publish(this);
  runtimeTrace.stop(updated);
  return updated;
}

