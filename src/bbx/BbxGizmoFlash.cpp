// Based on Betaflight flash_m25p16.c
// https://github.com/betaflight/betaflight/blob/master/src/main/drivers/flash/flash_m25p16.c

#include "BbxGizmoFlash.h"
#if 0
// Define the static member here
// Using SPI3_BASE to avoid CMSIS macro conflict with SPI3
SPIClass BbxGizmoFlash::spi(SPI3_BASE);

BbxGizmoFlash::BbxGizmoFlash(BbxConfig* conf) : config(conf) {
}

void BbxGizmoFlash::setup() {
    Serial.println("BBX: BbxGizmoFlash::setup() starting...");

    // Onboard flash on JHEF7DUAL is on SPI3, CS = PC13
    csPin = PC13;

    pinMode(csPin, OUTPUT);
    digitalWrite(csPin, HIGH);

    spi.begin();
    spi.beginTransaction(SPISettings(8000000, MSBFIRST, SPI_MODE0));

    flashDetected = readJedecId();

    if (flashDetected) {
        Serial.printf("BBX: Flash detected! JEDEC ID: 0x%06lX\n", flashJedecId);
    } else {
        Serial.println("BBX: ERROR - No flash chip detected!");
    }

    spi.endTransaction();
}

bool BbxGizmoFlash::readJedecId() {
    uint8_t cmd = 0x9F; // JEDEC ID command
    uint8_t rx[3] = {0};

    digitalWrite(csPin, LOW);
    spi.transfer(cmd);
    rx[0] = spi.transfer(0x00);
    rx[1] = spi.transfer(0x00);
    rx[2] = spi.transfer(0x00);
    digitalWrite(csPin, HIGH);

    flashJedecId = (rx[0] << 16) | (rx[1] << 8) | rx[2];

    if (rx[0] == 0x00 || rx[0] == 0xFF) {
        return false;
    }
    return true;
}

// Empty implementations for now
bool BbxGizmoFlash::writeOpen() { return false; }
void BbxGizmoFlash::write(const uint8_t *buf, const uint8_t len) {}
void BbxGizmoFlash::close() {}
void BbxGizmoFlash::erase() {}
void BbxGizmoFlash::dir() {}
void BbxGizmoFlash::bench() {}
void BbxGizmoFlash::info() {}
#endif