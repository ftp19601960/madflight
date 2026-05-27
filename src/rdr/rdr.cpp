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

#define MF_MOD "RDR"

#include "../madflight_features.h"
#include <Arduino.h> //Serial
#include "rdr.h"

//the gizmos
#if MF_RDR_ENABLE_LD2411S
  #include "RdrGizmoLD2411S.h"
#endif
#if MF_RDR_ENABLE_LD2413
  #include "RdrGizmoLD2413.h"
#endif
#if MF_RDR_ENABLE_USD1
  #include "RdrGizmoUSD1.h"
#endif
#if MF_RDR_ENABLE_SR04
  #include "RdrGizmoSR04.h"
#endif
#if MF_RDR_ENABLE_DTS6012M
  #include "RdrGizmoDTS6012M_UART.h"
  #include "RdrGizmoDTS6012M_I2C.h"
#endif
#if MF_RDR_ENABLE_VL53L3CX
  #include "RdrGizmoVL53L3CX.h"
#endif

//create global module instance
Rdr rdr;

int Rdr::setup() {
  cfg.printModule(MF_MOD);

  //create gizmo
  delete gizmo;
  switch(config.gizmo) {
    case Cfg::rdr_gizmo_enum::mf_NONE :
      gizmo = nullptr;
      break;
#if MF_RDR_ENABLE_LD2411S
    case Cfg::rdr_gizmo_enum::mf_LD2411S :
      gizmo = RdrGizmoLD2411S::create(&config, (RdrState*)this);
      break;
#endif
#if MF_RDR_ENABLE_LD2413
    case Cfg::rdr_gizmo_enum::mf_LD2413 :
      gizmo = RdrGizmoLD2413::create(&config, (RdrState*)this);
      break;
#endif
#if MF_RDR_ENABLE_USD1
    case Cfg::rdr_gizmo_enum::mf_USD1 :
      gizmo = RdrGizmoUSD1::create(&config, (RdrState*)this);
      break;
#endif
#if MF_RDR_ENABLE_SR04
    case Cfg::rdr_gizmo_enum::mf_SR04 :
      gizmo = RdrGizmoSR04::create(&config, (RdrState*)this);
      break;
#endif
#if MF_RDR_ENABLE_DTS6012M
    case Cfg::rdr_gizmo_enum::mf_DTS6012M :
      if(config.rdr_ser_bus >= 0) {
        if(config.rdr_i2c_bus >= 0) {
          Serial.println("RDR: WARNING - DTS6012M both RDR_SER_BUS and RDR_I2C_BUS configured, using SER_BUS");
        }
        gizmo = RdrGizmoDTS6012M_UART::create(&config, (RdrState*)this);
      }else{
        gizmo = RdrGizmoDTS6012M_I2C::create(&config, (RdrState*)this);
      }
      break;
#endif
#if MF_RDR_ENABLE_VL53L3CX
    case Cfg::rdr_gizmo_enum::mf_VL53L3CX :
      gizmo = RdrGizmoVL53L3CX::create(&config, (RdrState*)this);
      break;
#endif
    default :
      MF_LOGE("rdr", "Selected rdr_gizmo (enum=%d) is not compiled in for this board", (int)config.gizmo);
      gizmo = nullptr;
      break;
  }

  //check gizmo
  if(!installed() && config.gizmo != Cfg::rdr_gizmo_enum::mf_NONE) {
    cfg.printModule(MF_MOD, CfgClass::printModuleMode::CFG_ERROR);
    return -1001;
  }

  return 0;
}

bool Rdr::update() {
  runtimeTrace.start();
  bool updated = (gizmo != nullptr);
  updated = updated && gizmo->update();

  if(updated) {
    update_ts = micros();
    update_cnt++;

    topic.publish(this);
  }

  runtimeTrace.stop(updated);
  return updated;
}

