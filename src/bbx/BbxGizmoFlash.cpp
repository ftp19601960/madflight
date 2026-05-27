// SPI NOR flash blackbox gizmo.
// Generic 24-bit-address W25Q/M25P-style driver. See BbxGizmoFlash.h for the
// log-directory format.
//
// References:
//   https://github.com/betaflight/betaflight/blob/master/src/main/drivers/flash/flash_m25p16.c
//   Winbond W25Q series datasheet (rev L), Micron M25P16 datasheet

#include "BbxGizmoFlash.h"
#include "../hal/mf_log.h"
#include <Arduino.h>

#define TAG "bbx"

// SPI NOR command opcodes
static constexpr uint8_t CMD_WRITE_ENABLE  = 0x06;
static constexpr uint8_t CMD_READ_STATUS   = 0x05;
static constexpr uint8_t CMD_READ_DATA     = 0x03;
static constexpr uint8_t CMD_PAGE_PROGRAM  = 0x02;
static constexpr uint8_t CMD_SECTOR_ERASE  = 0x20; // 4 KB
static constexpr uint8_t CMD_CHIP_ERASE    = 0xC7;
static constexpr uint8_t CMD_JEDEC_ID      = 0x9F;
static constexpr uint8_t STATUS_WIP_BIT    = 0x01;

BbxGizmoFlash::BbxGizmoFlash(BbxConfig* conf) : config(conf) {
    spi   = config ? config->spi_bus : nullptr;
    csPin = config ? config->spi_cs  : -1;
}

//--------------------------------------------------------------------+
// Low-level SPI
//--------------------------------------------------------------------+

void BbxGizmoFlash::csLow()  { if(csPin >= 0) digitalWrite(csPin, LOW); }
void BbxGizmoFlash::csHigh() { if(csPin >= 0) digitalWrite(csPin, HIGH); }

void BbxGizmoFlash::cmd(uint8_t opcode) {
    csLow();
    spi->transfer(opcode);
    csHigh();
}

void BbxGizmoFlash::cmdAddr(uint8_t opcode, uint32_t addr) {
    csLow();
    spi->transfer(opcode);
    spi->transfer((addr >> 16) & 0xFF);
    spi->transfer((addr >> 8)  & 0xFF);
    spi->transfer( addr        & 0xFF);
    // caller continues the transfer or csHigh()s
}

uint8_t BbxGizmoFlash::readStatus() {
    csLow();
    spi->transfer(CMD_READ_STATUS);
    uint8_t s = spi->transfer(0x00);
    csHigh();
    return s;
}

void BbxGizmoFlash::waitBusy(uint32_t timeoutMs) {
    uint32_t t0 = millis();
    while (readStatus() & STATUS_WIP_BIT) {
        if (millis() - t0 > timeoutMs) {
            MF_LOGE(TAG, "flash WIP timeout");
            return;
        }
        // small yield
        if ((millis() - t0) > 1) delayMicroseconds(50);
    }
}

void BbxGizmoFlash::writeEnable() {
    cmd(CMD_WRITE_ENABLE);
}

bool BbxGizmoFlash::readJedecId() {
    uint8_t rx[3] = {0};
    csLow();
    spi->transfer(CMD_JEDEC_ID);
    rx[0] = spi->transfer(0x00);
    rx[1] = spi->transfer(0x00);
    rx[2] = spi->transfer(0x00);
    csHigh();
    flashJedecId = ((uint32_t)rx[0] << 16) | ((uint32_t)rx[1] << 8) | rx[2];
    return !(rx[0] == 0x00 || rx[0] == 0xFF);
}

void BbxGizmoFlash::decodeJedecId() {
    const uint8_t mfg = (flashJedecId >> 16) & 0xFF;
    const uint8_t mem = (flashJedecId >>  8) & 0xFF;
    const uint8_t cap =  flashJedecId        & 0xFF;
    flashSize = 0;
    flashName[0] = 0;

    // Most JEDEC NOR chips encode capacity as: size = 1 << cap (Winbond, Micron,
    // EON, ISSI, GigaDevice all follow this). Sanity-clamp to 1MB..64MB.
    if (cap >= 0x14 && cap <= 0x1A) {
        flashSize = 1UL << cap;
    }

    const char* mfgName = "?";
    switch (mfg) {
        case 0xEF: mfgName = "Winbond"; break;     // W25Qxx
        case 0x20: mfgName = "Micron"; break;      // M25Pxx
        case 0xC2: mfgName = "Macronix"; break;    // MX25Lxx
        case 0x1F: mfgName = "Atmel/Adesto"; break;
        case 0x9D: mfgName = "ISSI"; break;
        case 0xC8: mfgName = "GigaDevice"; break;
        case 0x1C: mfgName = "EON"; break;
        default: break;
    }
    snprintf(flashName, sizeof(flashName), "%.7s %02X%02X", mfgName, mem, cap);
}

//--------------------------------------------------------------------+
// Storage primitives
//--------------------------------------------------------------------+

void BbxGizmoFlash::readBytes(uint32_t addr, uint8_t* buf, uint32_t len) {
    if (!flashDetected || !buf || !len) return;
    cmdAddr(CMD_READ_DATA, addr);
    for (uint32_t i = 0; i < len; i++) {
        buf[i] = spi->transfer(0x00);
    }
    csHigh();
}

void BbxGizmoFlash::programPage(uint32_t addr, const uint8_t* buf, uint32_t len) {
    if (!flashDetected || !buf || !len) return;
    // caller guarantees: len <= 256 and the write does not cross a 256B page boundary
    writeEnable();
    cmdAddr(CMD_PAGE_PROGRAM, addr);
    for (uint32_t i = 0; i < len; i++) {
        spi->transfer(buf[i]);
    }
    csHigh();
    waitBusy(10); // page program: typ 0.4ms, max 3ms
}

void BbxGizmoFlash::eraseSector(uint32_t addr) {
    if (!flashDetected) return;
    writeEnable();
    cmdAddr(CMD_SECTOR_ERASE, addr & ~(BBX_FLASH_SECTOR_SIZE - 1));
    csHigh();
    waitBusy(500); // 4KB sector erase: typ 45ms, max 400ms
}

void BbxGizmoFlash::chipErase() {
    if (!flashDetected) return;
    writeEnable();
    cmd(CMD_CHIP_ERASE);
    // Chip erase: tens of seconds (e.g. W25Q128 max 200s)
    waitBusy(240000);
}

//--------------------------------------------------------------------+
// Directory
//--------------------------------------------------------------------+

bool BbxGizmoFlash::dirReadEntry(int index, DirEntry* out) {
    if (index < 0 || (uint32_t)index >= BBX_FLASH_MAX_LOGS) return false;
    readBytes(BBX_FLASH_DIR_OFFSET + index * BBX_FLASH_ENTRY_SIZE,
              (uint8_t*)out, sizeof(DirEntry));
    return true;
}

bool BbxGizmoFlash::dirWriteEntry(int index, const DirEntry* entry) {
    if (index < 0 || (uint32_t)index >= BBX_FLASH_MAX_LOGS) return false;
    // sizeof(DirEntry) is 32 -> always fits in one 256B page
    programPage(BBX_FLASH_DIR_OFFSET + index * BBX_FLASH_ENTRY_SIZE,
                (const uint8_t*)entry, sizeof(DirEntry));
    return true;
}

bool BbxGizmoFlash::dirPatchSize(int index, uint32_t finalSize) {
    if (index < 0 || (uint32_t)index >= BBX_FLASH_MAX_LOGS) return false;
    // Re-program only the 4-byte size field. NOR allows 1->0 transitions, so
    // patching a previously-erased (0xFFFFFFFF) field is safe.
    const uint32_t addr = BBX_FLASH_DIR_OFFSET + index * BBX_FLASH_ENTRY_SIZE
                          + offsetof(DirEntry, size);
    programPage(addr, (const uint8_t*)&finalSize, sizeof(finalSize));
    return true;
}

int BbxGizmoFlash::dirFindFreeSlot() {
    DirEntry e;
    for (uint32_t i = 0; i < BBX_FLASH_MAX_LOGS; i++) {
        if (!dirReadEntry(i, &e)) return -1;
        if (e.magic == 0xFFFFFFFF) return (int)i;
    }
    return -1;
}

uint32_t BbxGizmoFlash::dirNextDataOffset() {
    // Place new log immediately after the last *valid* (non-erased) entry.
    // An entry with size == 0xFFFFFFFF is treated as an aborted/full-region
    // log: skip past it by assuming it ran to flash end (conservative: refuse).
    uint32_t next = BBX_FLASH_DATA_OFFSET;
    DirEntry e;
    for (uint32_t i = 0; i < BBX_FLASH_MAX_LOGS; i++) {
        if (!dirReadEntry(i, &e)) break;
        if (e.magic == 0xFFFFFFFF) break;
        if (e.size == 0xFFFFFFFF) {
            // Open/aborted prior log -> we don't know where it ended; safest
            // is to refuse the new log until erase().
            return UINT32_MAX;
        }
        uint32_t end = e.start + e.size;
        // align to next sector so we don't pollute a partially-written sector
        end = (end + BBX_FLASH_SECTOR_SIZE - 1) & ~(BBX_FLASH_SECTOR_SIZE - 1);
        if (end > next) next = end;
    }
    return next;
}

//--------------------------------------------------------------------+
// Page buffer / write helpers
//--------------------------------------------------------------------+

void BbxGizmoFlash::ensureErased(uint32_t upToOffset) {
    // Erase every sector whose first byte falls in [erasedUpTo, upToOffset).
    while (erasedUpTo < upToOffset) {
        if (erasedUpTo >= flashSize) return;
        eraseSector(erasedUpTo);
        erasedUpTo += BBX_FLASH_SECTOR_SIZE;
    }
}

void BbxGizmoFlash::flushPage() {
    if (pageLen == 0) return;
    if (writeOffset + pageLen > flashSize) {
        // Out of space - drop and close.
        pageLen = 0;
        return;
    }
    ensureErased(writeOffset + pageLen);
    programPage(writeOffset, pageBuf, pageLen);
    writeOffset += pageLen;
    pageLen = 0;
}

//--------------------------------------------------------------------+
// BbxGizmo interface
//--------------------------------------------------------------------+

void BbxGizmoFlash::setup() {
    MF_LOGD(TAG, "BbxGizmoFlash::setup()");

    if (!spi || csPin < 0) {
        MF_LOGE(TAG, "flash setup - missing spi_bus or spi_cs");
        return;
    }

    pinMode(csPin, OUTPUT);
    digitalWrite(csPin, HIGH);

    spi->begin();
    spi->beginTransaction(SPISettings(BBX_FLASH_SPI_HZ, MSBFIRST, SPI_MODE0));

    // Releasing from any deep power-down / stuck WIP
    waitBusy(100);

    flashDetected = readJedecId();
    if (flashDetected) {
        decodeJedecId();
        if (flashSize == 0) {
            MF_LOGE(TAG, "flash JEDEC 0x%06lX - unknown capacity, disabling",
                    (unsigned long)flashJedecId);
            flashDetected = false;
        } else {
            MF_LOGI(TAG, "flash detected %s JEDEC=0x%06lX size=%lu KB",
                    flashName,
                    (unsigned long)flashJedecId,
                    (unsigned long)(flashSize / 1024));
        }
    } else {
        MF_LOGE(TAG, "no flash chip detected");
    }

    spi->endTransaction();

    openEntryIndex = -1;
    pageLen = 0;
}

bool BbxGizmoFlash::writeOpen() {
    if (!flashDetected) return false;
    close();

    spi->beginTransaction(SPISettings(BBX_FLASH_SPI_HZ, MSBFIRST, SPI_MODE0));

    int slot = dirFindFreeSlot();
    if (slot < 0) {
        MF_LOGW(TAG, "flash dir full - run erase first");
        spi->endTransaction();
        return false;
    }
    uint32_t start = dirNextDataOffset();
    if (start == UINT32_MAX || start >= flashSize) {
        MF_LOGW(TAG, "flash full or prior log not closed - run erase first");
        spi->endTransaction();
        return false;
    }

    openEntryIndex = slot;
    openStart      = start;
    writeOffset    = start;
    erasedUpTo     = start; // we'll erase the first sector on the first byte written
    pageLen        = 0;
    memset(pageBuf, 0xFF, sizeof(pageBuf));

    DirEntry e;
    memset(&e, 0xFF, sizeof(e)); // leave size = 0xFFFFFFFF for now
    e.magic     = BBX_FLASH_DIR_MAGIC | (uint32_t)slot;
    e.start     = start;
    e.timestamp = millis();
    snprintf(e.name, sizeof(e.name), "LOG_%05d.BIN", slot);
    dirWriteEntry(slot, &e);

    MF_LOGI(TAG, "flash log open slot=%d start=0x%lX name=%.*s",
            slot, (unsigned long)start, (int)sizeof(e.name), e.name);

    spi->endTransaction();
    return true;
}

void BbxGizmoFlash::write(const uint8_t *buf, const uint8_t len) {
    if (!flashDetected || openEntryIndex < 0 || !buf || !len) return;

    spi->beginTransaction(SPISettings(BBX_FLASH_SPI_HZ, MSBFIRST, SPI_MODE0));

    uint32_t i = 0;
    while (i < len) {
        // Bytes free in current page (page boundary = flash addr aligned to 256B)
        uint32_t pageAddr = writeOffset + pageLen;
        uint32_t pageFree = BBX_FLASH_PAGE_SIZE - (pageAddr % BBX_FLASH_PAGE_SIZE);
        if (pageFree > sizeof(pageBuf) - pageLen) pageFree = sizeof(pageBuf) - pageLen;

        uint32_t copy = (uint32_t)len - i;
        if (copy > pageFree) copy = pageFree;
        memcpy(pageBuf + pageLen, buf + i, copy);
        pageLen += copy;
        i       += copy;

        // Flush when the page buffer is at the next 256B address boundary
        if (((writeOffset + pageLen) % BBX_FLASH_PAGE_SIZE) == 0 ||
              pageLen == sizeof(pageBuf)) {
            flushPage();
            if (writeOffset >= flashSize) {
                MF_LOGW(TAG, "flash full - closing log");
                spi->endTransaction();
                close();
                return;
            }
        }
    }

    spi->endTransaction();
}

void BbxGizmoFlash::close() {
    if (!flashDetected || openEntryIndex < 0) return;

    spi->beginTransaction(SPISettings(BBX_FLASH_SPI_HZ, MSBFIRST, SPI_MODE0));
    flushPage();
    uint32_t finalSize = writeOffset - openStart;
    dirPatchSize(openEntryIndex, finalSize);
    spi->endTransaction();

    MF_LOGI(TAG, "flash log close slot=%d size=%lu bytes",
            openEntryIndex, (unsigned long)finalSize);

    openEntryIndex = -1;
    openStart   = 0;
    writeOffset = 0;
    erasedUpTo  = 0;
    pageLen     = 0;
}

void BbxGizmoFlash::erase() {
    if (!flashDetected) return;
    if (openEntryIndex >= 0) close();

    MF_LOGI(TAG, "flash chip erase (may take a long time)...");
    uint32_t t0 = millis();
    spi->beginTransaction(SPISettings(BBX_FLASH_SPI_HZ, MSBFIRST, SPI_MODE0));
    chipErase();
    spi->endTransaction();
    MF_LOGI(TAG, "flash erase done in %lu ms", (unsigned long)(millis() - t0));
}

void BbxGizmoFlash::dir() {
    if (!flashDetected) { MF_LOGW(TAG, "flash not detected"); return; }

    spi->beginTransaction(SPISettings(BBX_FLASH_SPI_HZ, MSBFIRST, SPI_MODE0));
    // dir() is user-invoked via CLI; print as a plain table (not MF_LOG so it stays clean)
    Serial.println("BBX: flash directory");
    Serial.println("    idx  name              start       size");
    DirEntry e;
    int count = 0;
    uint32_t used = 0;
    for (uint32_t i = 0; i < BBX_FLASH_MAX_LOGS; i++) {
        dirReadEntry(i, &e);
        if (e.magic == 0xFFFFFFFF) continue;
        if ((e.magic & 0xFFFF0000) != BBX_FLASH_DIR_MAGIC) continue;
        char name[17] = {0};
        memcpy(name, e.name, sizeof(e.name));
        if (e.size == 0xFFFFFFFF) {
            Serial.printf("    %3lu  %-16s  0x%08lX  <open/aborted>\n",
                          (unsigned long)i, name, (unsigned long)e.start);
        } else {
            Serial.printf("    %3lu  %-16s  0x%08lX  %lu bytes\n",
                          (unsigned long)i, name,
                          (unsigned long)e.start, (unsigned long)e.size);
            used += e.size;
        }
        count++;
    }
    spi->endTransaction();
    Serial.printf("BBX: %d log(s), %lu KB used / %lu KB total\n",
                  count,
                  (unsigned long)(used / 1024),
                  (unsigned long)(flashSize / 1024));
    // ^ keep raw Serial.printf for CLI table output
}

int BbxGizmoFlash::read(const char* filename, uint8_t **data) {
    if (data) *data = nullptr;
    if (!flashDetected || !filename || !data) return 0;

    spi->beginTransaction(SPISettings(BBX_FLASH_SPI_HZ, MSBFIRST, SPI_MODE0));
    DirEntry e;
    int found = -1;
    for (uint32_t i = 0; i < BBX_FLASH_MAX_LOGS; i++) {
        dirReadEntry(i, &e);
        if (e.magic == 0xFFFFFFFF) continue;
        if ((e.magic & 0xFFFF0000) != BBX_FLASH_DIR_MAGIC) continue;
        if (e.size == 0xFFFFFFFF) continue;
        char name[17] = {0};
        memcpy(name, e.name, sizeof(e.name));
        if (strcmp(name, filename) == 0) { found = (int)i; break; }
    }
    if (found < 0 || e.size == 0 || e.size > flashSize) {
        spi->endTransaction();
        return 0;
    }
    uint8_t* buf = (uint8_t*)malloc(e.size);
    if (!buf) {
        spi->endTransaction();
        MF_LOGE(TAG, "flash read - malloc failed");
        return 0;
    }
    readBytes(e.start, buf, e.size);
    spi->endTransaction();
    *data = buf;
    return (int)e.size;
}

void BbxGizmoFlash::bench() {
    if (!flashDetected) { MF_LOGW(TAG, "flash not detected"); return; }

    // Open a transient log, write 64 KB, then read it back.
    const uint32_t TEST_BYTES = 64 * 1024;
    uint8_t* buf = (uint8_t*)malloc(BBX_FLASH_PAGE_SIZE);
    if (!buf) { MF_LOGE(TAG, "bench malloc failed"); return; }
    for (uint32_t i = 0; i < BBX_FLASH_PAGE_SIZE; i++) buf[i] = (uint8_t)i;

    if (!writeOpen()) { free(buf); return; }

    uint32_t t0 = millis();
    for (uint32_t i = 0; i < TEST_BYTES; i += BBX_FLASH_PAGE_SIZE) {
        // write() len is uint8_t (max 255), so use 255-byte chunks
        write(buf, (uint8_t)255);
        write(buf + 255, (uint8_t)(BBX_FLASH_PAGE_SIZE - 255));
    }
    uint32_t writeMs = millis() - t0;

    int slot = openEntryIndex;
    close();

    // Read back
    DirEntry e;
    dirReadEntry(slot, &e);
    char name[17] = {0};
    memcpy(name, e.name, sizeof(e.name));
    uint8_t* readBuf = nullptr;
    t0 = millis();
    int n = read(name, &readBuf);
    uint32_t readMs = millis() - t0;

    MF_LOGI(TAG, "bench write %lu bytes in %lu ms = %.1f KB/s",
            (unsigned long)TEST_BYTES, (unsigned long)writeMs,
            writeMs ? (float)TEST_BYTES / writeMs : 0.0f);
    MF_LOGI(TAG, "bench read  %d bytes in %lu ms = %.1f KB/s",
            n, (unsigned long)readMs,
            readMs ? (float)n / readMs : 0.0f);

    if (readBuf) free(readBuf);
    free(buf);
}

void BbxGizmoFlash::info() {
    if (!flashDetected) { MF_LOGW(TAG, "flash not detected"); return; }
    spi->beginTransaction(SPISettings(BBX_FLASH_SPI_HZ, MSBFIRST, SPI_MODE0));
    uint32_t used = 0;
    DirEntry e;
    int count = 0;
    for (uint32_t i = 0; i < BBX_FLASH_MAX_LOGS; i++) {
        dirReadEntry(i, &e);
        if (e.magic == 0xFFFFFFFF) continue;
        if ((e.magic & 0xFFFF0000) != BBX_FLASH_DIR_MAGIC) continue;
        if (e.size != 0xFFFFFFFF) used += e.size;
        count++;
    }
    spi->endTransaction();
    MF_LOGI(TAG, "flash %s JEDEC=0x%06lX size=%lu KB sector=%lu page=%lu",
            flashName,
            (unsigned long)flashJedecId,
            (unsigned long)(flashSize / 1024),
            (unsigned long)BBX_FLASH_SECTOR_SIZE,
            (unsigned long)BBX_FLASH_PAGE_SIZE);
    MF_LOGI(TAG, "flash logs=%d/%lu used=%lu KB free=%lu KB",
            count, (unsigned long)BBX_FLASH_MAX_LOGS,
            (unsigned long)(used / 1024),
            (unsigned long)((flashSize - BBX_FLASH_DATA_OFFSET - used) / 1024));
}
