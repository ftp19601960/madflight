#pragma once

#include "bbx.h"
#include <SPI.h>

class BbxGizmoFlash : public BbxGizmo {
public:
    BbxGizmoFlash(BbxConfig* conf);

    void setup() override;
    bool writeOpen() override;
    void write(const uint8_t *buf, const uint8_t len) override;
    void close() override;
    void erase() override;
    void dir() override;
    void bench() override;
    void info() override;

private:
    BbxConfig* config = nullptr;

    // Static SPIClass for the onboard flash
    static SPIClass spi;

    int csPin = -1;
    bool flashDetected = false;
    uint32_t flashJedecId = 0;

    bool readJedecId();
};