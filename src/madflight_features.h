/*==========================================================================================
madflight_features.h - compile-time feature & gizmo selection

Philosophy:
  - HARDWARE TOPOLOGY is compile-time (macros). Examples:
      * which sensor chips are physically possible on this board
      * whether the IMU is on SPI or I2C
      * which modules even exist (GPS yes/no, lua yes/no, blackbox yes/no)
  - TUNING is runtime (the madflight_config string / EEPROM). Examples:
      * pin numbers, bus numbers, i2c addresses
      * sample rates, filter cutoffs, calibration offsets
      * PID gains, flightmode mapping

Defaults: ALL features ON, ALL gizmos compiled. This preserves the existing "one binary
runs anywhere" behavior. To strip code, set the relevant macros to 0 in your env's
build_flags or your board header BEFORE this file is included.

Conventions:
  MF_USE_<module>      0/1   compile the module at all
  MF_<MOD>_ENABLE_<x>  0/1   compile gizmo x for module MOD (only if MF_USE_<mod>=1)
  MF_USE_I2C           0/1   compile the I2C HAL bus init (auto-derived)
  MF_USE_SPI           0/1   compile the SPI HAL bus init (auto-derived)
  MF_USE_ADC           0/1   compile the ADC code (auto-derived)
  MF_USE_PWM           0/1   compile servo/oneshot PWM driver
  MF_USE_DSHOT         0/1   compile DShot output driver

Stripping a whole module via build_src_filter is the next step (saves linker work too):
  [env:my_board]
  build_src_filter = +<*> -<gps/> -<ofl/> -<rdr/> -<lua/>
  build_flags = -D MF_USE_GPS=0 -D MF_USE_OFL=0 -D MF_USE_RDR=0 -D MF_USE_LUA=0
===========================================================================================*/
#pragma once

//==============================================================================
// STRIP-UNUSED MODE
//==============================================================================
// MF_STRIP_UNUSED=0 (default): every gizmo driver compiles in, runtime can
//   pick any chip listed by the board string. "One binary runs anywhere."
// MF_STRIP_UNUSED=1: gizmo drivers default to OFF; the board header must
//   explicitly enable each chip it actually has. Board headers emitted by
//   extras/betaflight_target_converter set this to 1 and then enable only the
//   chips the target uses.
#ifndef MF_STRIP_UNUSED
  #define MF_STRIP_UNUSED 0
#endif
#ifndef MF_DEFAULT_ENABLE
  #if MF_STRIP_UNUSED
    #define MF_DEFAULT_ENABLE 0
  #else
    #define MF_DEFAULT_ENABLE 1
  #endif
#endif

//==============================================================================
// MULTI-INSTANCE SENSOR COUNTS
//==============================================================================
// MF_IMU_COUNT declares how many IMU chips the board physically carries.
// Today the runtime cfg + Imu class are single-instance (count==1); the macro
// exists so that:
//   * dual-IMU board headers can announce their topology now,
//   * the cfg layer can reject indexed keys (imu1_*, imu2_*) cleanly instead
//     of silently aliasing them to the primary IMU,
//   * downstream multi-IMU fusion work has a single source of truth to key on.
#ifndef MF_IMU_COUNT
  #define MF_IMU_COUNT 1
#endif
#if MF_IMU_COUNT > 1
  #error "MF_IMU_COUNT > 1 is not yet supported by the Imu runtime (multi-IMU fusion is on the roadmap, not implemented). Pin this to 1 for now, or wire up the secondary instances and fusion before raising it."
#endif

//==============================================================================
// MODULE-LEVEL ENABLE FLAGS  (top-level on/off for entire subsystems)
//==============================================================================
// Core flight modules - typically always on
#ifndef MF_USE_IMU
  #define MF_USE_IMU       1   // Inertial measurement (required for flight)
#endif
#ifndef MF_USE_AHR
  #define MF_USE_AHR       1   // Attitude estimator
#endif
#ifndef MF_USE_PID
  #define MF_USE_PID       1   // Rate controller
#endif
#ifndef MF_USE_OUT
  #define MF_USE_OUT       1   // Motor/servo outputs
#endif
#ifndef MF_USE_RCL
  #define MF_USE_RCL       1   // Receiver link
#endif
#ifndef MF_USE_LED
  #define MF_USE_LED       1   // LED indicator
#endif
#ifndef MF_USE_CLI
  #define MF_USE_CLI       1   // CLI / console
#endif

// Optional sensors / features
#ifndef MF_USE_BAR
  #define MF_USE_BAR       1   // Barometer
#endif
#ifndef MF_USE_MAG
  #define MF_USE_MAG       1   // Magnetometer
#endif
#ifndef MF_USE_GPS
  #define MF_USE_GPS       1   // GPS
#endif
#ifndef MF_USE_BAT
  #define MF_USE_BAT       1   // Battery monitor
#endif
#ifndef MF_USE_OFL
  #define MF_USE_OFL       1   // Optical flow
#endif
#ifndef MF_USE_RDR
  #define MF_USE_RDR       1   // Radar / lidar / ultrasonic rangefinder
#endif
#ifndef MF_USE_BBX
  #define MF_USE_BBX       1   // Blackbox SD card / flash
#endif
#ifndef MF_USE_LUA
  #define MF_USE_LUA       1   // Lua scripting
#endif
#ifndef MF_USE_ALT
  #define MF_USE_ALT       1   // Altitude estimator (needs BAR)
#endif
#ifndef MF_USE_NAV
  #define MF_USE_NAV       1   // Nav module
#endif

//==============================================================================
// PER-GIZMO ENABLE FLAGS  (which sensor drivers compile inside each module)
//==============================================================================
// --- BAR barometer gizmos ---
#ifndef MF_BAR_ENABLE_BMP280
  #define MF_BAR_ENABLE_BMP280  MF_DEFAULT_ENABLE
#endif
#ifndef MF_BAR_ENABLE_BMP390
  #define MF_BAR_ENABLE_BMP390  MF_DEFAULT_ENABLE   // also covers BMP388
#endif
#ifndef MF_BAR_ENABLE_BMP580
  #define MF_BAR_ENABLE_BMP580  MF_DEFAULT_ENABLE
#endif
#ifndef MF_BAR_ENABLE_MS5611
  #define MF_BAR_ENABLE_MS5611  MF_DEFAULT_ENABLE
#endif
#ifndef MF_BAR_ENABLE_HP203B
  #define MF_BAR_ENABLE_HP203B  MF_DEFAULT_ENABLE
#endif
#ifndef MF_BAR_ENABLE_DPS310
  #define MF_BAR_ENABLE_DPS310  MF_DEFAULT_ENABLE
#endif

// --- IMU gizmos ---
#ifndef MF_IMU_ENABLE_MPU6000
  #define MF_IMU_ENABLE_MPU6000  MF_DEFAULT_ENABLE
#endif
#ifndef MF_IMU_ENABLE_MPU6050
  #define MF_IMU_ENABLE_MPU6050  MF_DEFAULT_ENABLE
#endif
#ifndef MF_IMU_ENABLE_MPU6500
  #define MF_IMU_ENABLE_MPU6500  MF_DEFAULT_ENABLE
#endif
#ifndef MF_IMU_ENABLE_MPU9150
  #define MF_IMU_ENABLE_MPU9150  MF_DEFAULT_ENABLE
#endif
#ifndef MF_IMU_ENABLE_MPU9250
  #define MF_IMU_ENABLE_MPU9250  MF_DEFAULT_ENABLE
#endif
#ifndef MF_IMU_ENABLE_ICM42688
  #define MF_IMU_ENABLE_ICM42688 MF_DEFAULT_ENABLE
#endif
#ifndef MF_IMU_ENABLE_ICM45686
  #define MF_IMU_ENABLE_ICM45686 MF_DEFAULT_ENABLE
#endif
#ifndef MF_IMU_ENABLE_BMI270
  #define MF_IMU_ENABLE_BMI270   MF_DEFAULT_ENABLE
#endif
#ifndef MF_IMU_ENABLE_LSM6DSO
  #define MF_IMU_ENABLE_LSM6DSO  MF_DEFAULT_ENABLE
#endif
#ifndef MF_IMU_ENABLE_LSM6DSV
  #define MF_IMU_ENABLE_LSM6DSV  MF_DEFAULT_ENABLE
#endif
#ifndef MF_IMU_ENABLE_LSM6DSV16B
  #define MF_IMU_ENABLE_LSM6DSV16B MF_DEFAULT_ENABLE
#endif

// IMU bus presence — board hard-wires IMU bus type. Default both on.
#ifndef MF_IMU_HAS_SPI
  #define MF_IMU_HAS_SPI   1
#endif
#ifndef MF_IMU_HAS_I2C
  #define MF_IMU_HAS_I2C   1
#endif

// --- MAG magnetometer gizmos ---
#ifndef MF_MAG_ENABLE_QMC5883L
  #define MF_MAG_ENABLE_QMC5883L MF_DEFAULT_ENABLE
#endif
#ifndef MF_MAG_ENABLE_QMC5883P
  #define MF_MAG_ENABLE_QMC5883P MF_DEFAULT_ENABLE
#endif
#ifndef MF_MAG_ENABLE_QMC6309
  #define MF_MAG_ENABLE_QMC6309  MF_DEFAULT_ENABLE
#endif
#ifndef MF_MAG_ENABLE_RM3100
  #define MF_MAG_ENABLE_RM3100   MF_DEFAULT_ENABLE
#endif
#ifndef MF_MAG_ENABLE_BMM150
  #define MF_MAG_ENABLE_BMM150   MF_DEFAULT_ENABLE
#endif

// --- BAT battery monitor gizmos ---
#ifndef MF_BAT_ENABLE_ADC
  #define MF_BAT_ENABLE_ADC      MF_DEFAULT_ENABLE
#endif
#ifndef MF_BAT_ENABLE_INA226
  #define MF_BAT_ENABLE_INA226   MF_DEFAULT_ENABLE
#endif
#ifndef MF_BAT_ENABLE_INA228
  #define MF_BAT_ENABLE_INA228   MF_DEFAULT_ENABLE
#endif

// --- RCL receiver link gizmos ---
#ifndef MF_RCL_ENABLE_CRSF
  #define MF_RCL_ENABLE_CRSF     MF_DEFAULT_ENABLE
#endif
#ifndef MF_RCL_ENABLE_SBUS
  #define MF_RCL_ENABLE_SBUS     MF_DEFAULT_ENABLE
#endif
#ifndef MF_RCL_ENABLE_DSM
  #define MF_RCL_ENABLE_DSM      MF_DEFAULT_ENABLE
#endif
#ifndef MF_RCL_ENABLE_PPM
  #define MF_RCL_ENABLE_PPM      MF_DEFAULT_ENABLE
#endif
#ifndef MF_RCL_ENABLE_MAVLINK
  #define MF_RCL_ENABLE_MAVLINK  MF_DEFAULT_ENABLE
#endif

// --- GPS gizmos ---
#ifndef MF_GPS_ENABLE_UBLOX
  #define MF_GPS_ENABLE_UBLOX    MF_DEFAULT_ENABLE
#endif
#ifndef MF_GPS_ENABLE_NMEA
  #define MF_GPS_ENABLE_NMEA     MF_DEFAULT_ENABLE
#endif

// --- BBX blackbox gizmos ---
#ifndef MF_BBX_ENABLE_SDCARD
  #define MF_BBX_ENABLE_SDCARD   MF_DEFAULT_ENABLE
#endif
#ifndef MF_BBX_ENABLE_FLASH
  #define MF_BBX_ENABLE_FLASH    MF_DEFAULT_ENABLE
#endif

// --- OFL optical-flow gizmos ---
#ifndef MF_OFL_ENABLE_PMW3901
  #define MF_OFL_ENABLE_PMW3901  MF_DEFAULT_ENABLE
#endif
#ifndef MF_OFL_ENABLE_PMW3901U
  #define MF_OFL_ENABLE_PMW3901U MF_DEFAULT_ENABLE
#endif

// --- RDR rangefinder / radar gizmos ---
#ifndef MF_RDR_ENABLE_LD2411S
  #define MF_RDR_ENABLE_LD2411S  MF_DEFAULT_ENABLE
#endif
#ifndef MF_RDR_ENABLE_LD2413
  #define MF_RDR_ENABLE_LD2413   MF_DEFAULT_ENABLE
#endif
#ifndef MF_RDR_ENABLE_USD1
  #define MF_RDR_ENABLE_USD1     MF_DEFAULT_ENABLE
#endif
#ifndef MF_RDR_ENABLE_SR04
  #define MF_RDR_ENABLE_SR04     MF_DEFAULT_ENABLE
#endif
#ifndef MF_RDR_ENABLE_DTS6012M
  #define MF_RDR_ENABLE_DTS6012M MF_DEFAULT_ENABLE
#endif
#ifndef MF_RDR_ENABLE_VL53L3CX
  #define MF_RDR_ENABLE_VL53L3CX MF_DEFAULT_ENABLE
#endif

//==============================================================================
// AUTO-DERIVED BUS PRESENCE FLAGS
// These are computed from the above. A board can override them explicitly.
//==============================================================================
#ifndef MF_USE_I2C
  #if (MF_USE_BAR) || (MF_USE_MAG) || (MF_USE_BAT && MF_BAT_ENABLE_INA226) || \
      (MF_USE_BAT && MF_BAT_ENABLE_INA228) || (MF_USE_IMU && MF_IMU_HAS_I2C)
    #define MF_USE_I2C 1
  #else
    #define MF_USE_I2C 0
  #endif
#endif

#ifndef MF_USE_SPI
  #if (MF_USE_IMU && MF_IMU_HAS_SPI) || (MF_USE_BBX && MF_BBX_ENABLE_SDCARD)
    #define MF_USE_SPI 1
  #else
    #define MF_USE_SPI 0
  #endif
#endif

#ifndef MF_USE_ADC
  #if (MF_USE_BAT && MF_BAT_ENABLE_ADC)
    #define MF_USE_ADC 1
  #else
    #define MF_USE_ADC 0
  #endif
#endif

// PWM (servos/oneshot) and DShot are always on by default. Set to 0 if your vehicle
// doesn't need them (e.g. AHRS-only test rig).
#ifndef MF_USE_PWM
  #define MF_USE_PWM   1
#endif
#ifndef MF_USE_DSHOT
  #define MF_USE_DSHOT 1
#endif

//==============================================================================
// SANITY HELPERS
//==============================================================================
// "MF_IF(cond, expr)" → expr if cond is 1, nothing if 0. Useful for shrinking
// switch cases where a case label depends on a gizmo being compiled in.
#define MF_IF_1(...) __VA_ARGS__
#define MF_IF_0(...)
#define MF_IF_EVAL(c, ...) MF_IF_##c(__VA_ARGS__)
#define MF_IF(c, ...) MF_IF_EVAL(c, __VA_ARGS__)
