#pragma once

#define MADFLIGHT_VERSION "madflight v2.3.1"

#include <Arduino.h>
#include "madflight_features.h" //compile-time feature/gizmo selection

// Core (always)
#include "cfg/cfg.h" //Config
#include "hal/hal.h" //HAL
#include "tbx/tbx.h" //Toolbox common tools
#include "veh/veh.h" //Vehicle info

// Optional modules - included only when enabled (header still safe to include
// because every public type is declared, but disabled modules' .cpp won't be
// compiled when build_src_filter strips them, and disabled module sites in
// madflight.h compile out via MF_USE_<mod> guards).
#if MF_USE_AHR
  #include "ahr/ahr.h" //AHRS
#endif
#if MF_USE_ALT
  #include "alt/alt.h" //Altitude estimators
#endif
#if MF_USE_CLI
  #include "cli/cli.h" //Command Line Interface
#endif
#if MF_USE_BAR
  #include "bar/bar.h" //Barometer sensor
#endif
#if MF_USE_BAT
  #include "bat/bat.h" //Battery sensor
#endif
#if MF_USE_BBX
  #include "bbx/bbx.h" //Blackbox SDCARD
#endif
#if MF_USE_GPS
  #include "gps/gps.h" //GPS
#endif
#if MF_USE_IMU
  #include "imu/imu.h" //IMU
#endif
#if MF_USE_LED
  #include "led/led.h" //LED
#endif
#if MF_USE_LUA
  #include "lua/lua.h" //Lua scripting
#endif
#if MF_USE_MAG
  #include "mag/mag.h" //Magnetometer sensor
#endif
#if MF_USE_OFL
  #include "ofl/ofl.h" //Optical flow sensor
#endif
#if MF_USE_OUT
  #include "out/out.h" //Outputs (motor, servo)
#endif
#if MF_USE_PID
  #include "pid/pid.h" //PIDController control
#endif
#if MF_USE_RCL
  #include "rcl/rcl.h" //RC radio link
#endif
#if MF_USE_RDR
  #include "rdr/rdr.h" //Radar, lidar, ultrasonic sensors
#endif
