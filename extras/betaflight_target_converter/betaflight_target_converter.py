import re
import os
import datetime 

DEBUG = False
#DEBUG = True

source_dirname = "betaflight_source" # copy from https://github.com/betaflight/unified-targets/tree/master/configs/default
destination_path = "../../src/brd/betaflight/"
destination_prefix = ""

CMT = " // "

def main() :
    for filename in os.listdir(source_dirname) :
        convert(filename)
        if DEBUG: return

def toInt(d) :
    try:
        return int(d)
    except ValueError:
        return 0

def convert(filename) :
    def toint(s) :
        try:
            return int(s)
        except ValueError:
            return 0
    
    #in and output files
    infile           = source_dirname + "/" + filename
    strippedfilename = re.sub(r"(.config$)", r"", filename)
    outfilename      = destination_prefix + strippedfilename + ".h"
    outfile          = destination_path + outfilename

    #read lines from infile
    f = open(infile,"r")
    lines = f.readlines()
    f.close()

    #don't parse files that are too short
    if len(lines)<10 : return

    #parse lines to topics
    defines = []
    board_name = ""
    manufacturer_id = ""

    # Pre-scan to figure out which blackbox device the target actually uses.
    # Boards routinely declare BOTH a SDCARD_CS pin and a FLASH_CS pin in the
    # resource section even when only one of them is populated, and the real
    # selection lives in `set blackbox_device = ...` in the master section.
    # Without this pre-scan we would always pick SDSPI on boards like the
    # Matek F405-TE, which actually log to the onboard SPI NOR.
    blackbox_device = ""  # "SPIFLASH", "SDCARD", or "" (unknown)
    for _line in lines:
        _s = re.sub(" +", " ", _line.strip().replace("\t", " "))
        if _s.startswith("set blackbox_device"):
            _parts = _s.split("=")
            if len(_parts) == 2:
                blackbox_device = _parts[1].strip().upper()
    if not blackbox_device:
        # Some old configs omit `set blackbox_device` and rely on
        # USE_FLASH_xxx alone meaning "log to SPI flash".
        for _line in lines:
            if _line.strip().startswith("#define USE_FLASH"):
                blackbox_device = "SPIFLASH"
                break

    # Tracked chip sets for emitting compile-time MF_*_ENABLE_* macros.
    # Names here MUST match the suffixes used in src/madflight_features.h.
    def _norm(name):
        # Strip leading "SPI_" that Betaflight occasionally puts after the
        # USE_<KIND>_ prefix (e.g. USE_BARO_SPI_BMP280).
        if name.startswith("SPI_"):
            name = name[4:]
        return name
    imu_chips = []   # e.g. ["ICM42688"], aliases collapsed below
    bar_chips = []
    mag_chips = []

    for line in lines:
        line = line.strip();
        line = line.replace("\t" ," ")
        line = re.sub(" +", " ", line) #replace multiple spaces with one space 
        p = (line + "   ").split(" ") #add dummy spaces to fill at least p[4]
        for i in range(4): p[i] = p[i].strip()

        if p[0] == "#define" : # example: #define USE_ACC_SPI_MPU6000
            nme = p[1]
            val = p[2]
            if nme.startswith("USE_GYRO_SPI_") :
                val = _norm(nme.replace("USE_GYRO_SPI_", ""))
                defines.append( "imu_gizmo " + val + CMT + line )
                if val not in imu_chips: imu_chips.append(val)
            elif nme.startswith("USE_BARO_") :
                val = _norm(nme.replace("USE_BARO_", ""))
                defines.append( "bar_gizmo " + val + CMT + line )
                if val not in bar_chips: bar_chips.append(val)
            elif nme.startswith("USE_MAG_") :
                val = _norm(nme.replace("USE_MAG_", ""))
                defines.append( "mag_gizmo " + val + CMT + line )
                if val not in mag_chips: mag_chips.append(val)
            #else:
                #defines.append( "# " + line )

        if p[0] == "board_name" : # example: board_name MATEKH743
            board_name = p[1]

        if p[0] == "manufacturer_id" : # example: manufacturer_id MTKS
            manufacturer_id = p[1] 

        if p[0] == "resource" : # example: resource SERIAL_TX 1 A09
            r = p[1]
            i = toInt(p[2]) # 1-based instance int
            bus = str(i - 1) # 0-based string
            pin = "P" + re.sub(r"0([0-9])", r"\1", p[3]) #convert pin name from C01 to PC1
            if   r == "SERIAL_TX" : defines.append( "pin_ser" + bus + "_tx " + pin + CMT + line )
            elif r == "SERIAL_RX" : defines.append( "pin_ser" + bus + "_rx " + pin + CMT + line )
            elif r == "INVERTER"  : defines.append( "pin_ser" + bus + "_inv " + pin + CMT + line )
            elif r == "SPI_SCK"   : defines.append( "pin_spi" + bus + "_sclk " + pin + CMT + line )
            elif r == "SPI_MISO"  : defines.append( "pin_spi" + bus + "_miso " + pin + CMT + line)
            elif r == "SPI_MOSI"  : defines.append( "pin_spi" + bus + "_mosi " + pin + CMT + line)
            elif r == "I2C_SCL"   : defines.append( "pin_i2c" + bus + "_scl " + pin + CMT + line )
            elif r == "I2C_SDA"   : defines.append( "pin_i2c" + bus + "_sda " + pin + CMT + line )
            elif r == "MOTOR"     : defines.append( "pin_out" + bus + " " + pin + CMT + line )
            elif r == "LED" and i==1 : defines.append( "pin_led " + pin + CMT + line )
            elif r == "PPM" and i==1 : defines.append( "pin_rcl_ppm " + pin + CMT + line )
            elif r == "ADC_BATT" and i==1 : 
                defines.append( "pin_bat_v " + pin + CMT + line )
                defines.append( "bat_gizmo ADC" )
            elif r == "ADC_CURR" and i==1 : 
                defines.append( "pin_bat_i " + pin + CMT + line )
                defines.append( "bat_gizmo ADC" )
            elif r == "SDIO_CK" and i==1 : defines.append( "pin_mmc_clk " + pin + CMT + line )
            elif r == "SDIO_CMD" and i==1 : defines.append( "pin_mmc_cmd " + pin + CMT + line )
            elif r == "SDIO_D0" and i==1 : 
                defines.append( "pin_mmc_dat " + pin + CMT + line )
                defines.append( "bbx_gizmo SDMMC" )
            elif r == "GYRO_EXTI" and i==1 : defines.append( "pin_imu_int " + pin + CMT + line )
            elif r == "GYRO_CS" and i==1 : defines.append( "pin_imu_cs " + pin + CMT + line )
            elif r == "SDCARD_CS" and i==1 :
                if blackbox_device in ("", "SDCARD"):
                    defines.append( "pin_bbx_cs " + pin + CMT + line )
                    defines.append( "bbx_gizmo SDSPI" )
                else:
                    defines.append( CMT + line )
            elif r == "FLASH_CS" and i==1 :
                if blackbox_device == "SPIFLASH":
                    defines.append( "pin_bbx_cs " + pin + CMT + line )
                    defines.append( "bbx_gizmo FLASH" )
                else:
                    defines.append( CMT + line )
            else :
                defines.append( CMT + line )

        if p[0] == "set" : #example: set mag_i2c_device = 1
            n = p[1]
            v = p[3]
            bus = str(toInt(v) - 1);
            if   n == "mag_i2c_device" : defines.append( "mag_i2c_bus " + bus + CMT + line )
            elif n == "baro_i2c_device" : defines.append( "bar_i2c_bus " + bus + CMT + line )
            #not needed --> elif n == "gyro_1_bustype" : defines.append( "imu_bus_type " + v + CMT + line )
            elif n == "gyro_1_spibus" : defines.append( "imu_spi_bus " + bus + CMT + line )
            elif n == "gyro_1_sensor_align" : defines.append( "imu_align " + v + CMT + line )
            elif n == "sdcard_spi_bus" : defines.append( "bbx_spi_bus " + bus + CMT + line )
            elif n == "flash_spi_bus" :
                if blackbox_device == "SPIFLASH":
                    defines.append( "bbx_spi_bus " + bus + CMT + line )
                else:
                    defines.append( CMT + line )
            else :
                defines.append( CMT + line )

    #debug print topics
    # print( "defines:", defines )
    # print( "board_name:", board_name )
    # print( "manufacturer_id:", manufacturer_id )

    # Detect ambiguity: madflight runtime cfg silently keeps the LAST value
    # for any key, so if the Betaflight target lists e.g. two
    # `#define USE_GYRO_SPI_*` chips (dual-gyro boards, optional bus chips,
    # multi-variant unified targets), the user would unknowingly run with the
    # wrong driver. We force the build to fail until the user picks one.
    #
    # For each ambiguous key we:
    #   1. comment out every candidate inside the R""(...) board literal
    #   2. emit a C++ #error outside the literal listing the candidates
    AMBIGUOUS_KEYS = (
        "imu_gizmo", "bar_gizmo", "mag_gizmo",
        "imu_spi_bus", "imu_align",
        "bbx_gizmo", "pin_bbx_cs", "bbx_spi_bus",
        "bat_gizmo",
    )
    ambiguous = {}  # key -> list of candidate value strings
    for key in AMBIGUOUS_KEYS:
        hits = []
        for idx, d in enumerate(defines):
            s = d.lstrip()
            # Skip lines already commented out.
            if s.startswith(CMT.strip()):
                continue
            parts = s.split(None, 1)
            if len(parts) >= 1 and parts[0] == key:
                val = parts[1].split(CMT)[0].strip() if len(parts) > 1 else ""
                hits.append((idx, val))
        if len(hits) > 1:
            ambiguous[key] = [v for _, v in hits]
            # Comment out every candidate inside the board literal.
            for idx, _ in hits:
                defines[idx] = CMT.strip() + " AMBIGUOUS " + defines[idx]

    #output madflight target header file
    f = open(outfile,"w")

    def fprint(txt) :
        if DEBUG : print( txt )
        else : f.write(txt + "\n")

    fprint( "/*==============================================================================" )
    fprint( "Generated on: " + str(datetime.datetime.now()) )
    fprint( "Generated by: betaflight_target_converter.py" )
    fprint( "Source: https://github.com/betaflight/unified-targets" )
    fprint( "Board name: " + board_name )
    fprint( "Manufacturer ID: " + manufacturer_id )
    fprint( "" )
    fprint( "//copy this line to madflight.ino to use this flight controller" )
    fprint( "#define MF_BOARD \"brd/betaflight/" + outfilename + "\"" )
    fprint( "" )
    fprint( "Note: madflight will pick the last sensor defined here, this might not be the sensor that is actually on the board. Comment the offending sensors out, or use madflight_config to override." )
    fprint( "==============================================================================*/" )

    fprint( "" )
    fprint( "#define MF_BOARD_NAME \"BETAFLIGHT-" + strippedfilename + "\"" )
    mcu_re = re.search(r"\bSTM32\w+", lines[0] + " " + lines[1]);
    if mcu_re : fprint( "#define MF_MCU_NAME \"" + mcu_re.group() + "\"" )

    fprint( "" )

    # Compile-time stripping: turn off every gizmo by default, then enable
    # only the chips this target actually has. Saves flash, RAM, and link time.
    # All Betaflight unified targets put the IMU on SPI; I2C IMU support is
    # never needed here.
    fprint( "// Compile-time HW topology (stripping unused drivers)." )
    fprint( "#define MF_STRIP_UNUSED 1" )
    fprint( "#define MF_IMU_HAS_SPI 1" )
    fprint( "#define MF_IMU_HAS_I2C 0" )
    # Ambiguous keys are NOT auto-enabled here; the #error directive emitted
    # above forces the user to first uncomment exactly one candidate inside
    # madflight_board[], then add the matching MF_*_ENABLE_<chip> 1 line.
    if "imu_gizmo" not in ambiguous:
        for c in imu_chips:
            fprint( "#define MF_IMU_ENABLE_" + c + " 1" )
    if "bar_gizmo" not in ambiguous:
        for c in bar_chips:
            fprint( "#define MF_BAR_ENABLE_" + c + " 1" )
    if "mag_gizmo" not in ambiguous:
        for c in mag_chips:
            fprint( "#define MF_MAG_ENABLE_" + c + " 1" )
    if blackbox_device == "SPIFLASH":
        fprint( "#define MF_BBX_ENABLE_FLASH 1" )
    elif blackbox_device == "SDCARD":
        fprint( "#define MF_BBX_ENABLE_SDCARD 1" )
    fprint( "" )

    # Emit a hard #error for every ambiguous key so the build fails until the
    # user resolves the choice by uncommenting exactly one candidate inside
    # madflight_board[] (and deleting the matching #error line).
    for key, vals in ambiguous.items():
        fprint( "#error \"" + outfilename + ": multiple " + key
                + " candidates found (" + ", ".join(vals)
                + "). Uncomment exactly one inside madflight_board[] and"
                + " delete this #error.\"" )
    if ambiguous:
        fprint( "" )

    fprint( 'const char madflight_board[] = R""(' )
    fprint( 'imu_bus_type SPI' )  #all bf controllers use SPI
    for define in defines:
        fprint( define.strip() )
    fprint( ')""; //end of madflight_board' )

    fprint( "" )
    fprint( "" )
    fprint( "/*" )
    fprint( "#==============================================================================" )
    fprint( "# BetaFlight Source file" )
    fprint( "#==============================================================================" )
    fprint( "".join(lines) )
    fprint( "*/" )

    f.close()

main()