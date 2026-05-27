#pragma once

#include "bbx.h"
#include <SPI.h>

//
// SPI NOR flash blackbox gizmo.
//
// Supports standard SFDP/JEDEC-compatible serial NOR chips (W25Qxx, M25Pxx,
// EN25Q, etc.) using the common 24-bit address command set:
//   0x9F JEDEC ID, 0x05 RDSR, 0x06 WREN, 0x03 READ,
//   0x02 PAGE PROGRAM (256B), 0x20 SECTOR ERASE (4 KB),
//   0xD8 BLOCK ERASE (64 KB), 0xC7 CHIP ERASE.
//
// Simple log layout (no general-purpose filesystem):
//
//   sector 0          : directory (up to BBX_FLASH_MAX_LOGS entries x 32 B)
//   sector 1 .. N-1   : log data, written sequentially, sector-erased
//                       just-in-time as the write head advances.
//
// Directory entry (32 B):
//   uint32_t magic      // 0xB1B0xxxx (xxxx = entry index), 0xFFFFFFFF = unused
//   uint32_t start      // byte offset of log start in flash
//   uint32_t size       // log length in bytes (0xFFFFFFFF = open / aborted)
//   uint32_t timestamp  // millis() at writeOpen (informational)
//   char     name[16]   // null-padded log name (e.g. "LOG_00001.BIN")
//
// The size field is written at close() by flipping 1->0 bits in the already
// erased word (allowed by NOR), so closing a log does NOT require a directory
// sector erase. erase() chip-erases everything.
//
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
    int  read(const char* filename, uint8_t **data) override;

private:
    static constexpr uint32_t BBX_FLASH_PAGE_SIZE   = 256;
    static constexpr uint32_t BBX_FLASH_SECTOR_SIZE = 4096;
    static constexpr uint32_t BBX_FLASH_DIR_OFFSET  = 0;
    static constexpr uint32_t BBX_FLASH_DATA_OFFSET = BBX_FLASH_SECTOR_SIZE; // dir uses sector 0
    static constexpr uint32_t BBX_FLASH_ENTRY_SIZE  = 32;
    static constexpr uint32_t BBX_FLASH_MAX_LOGS    = BBX_FLASH_SECTOR_SIZE / BBX_FLASH_ENTRY_SIZE; // 128
    static constexpr uint32_t BBX_FLASH_DIR_MAGIC   = 0xB1B00000;
    static constexpr uint32_t BBX_FLASH_SPI_HZ      = 8000000;

    struct DirEntry {
        uint32_t magic;
        uint32_t start;
        uint32_t size;
        uint32_t timestamp;
        char     name[16];
    };
    static_assert(sizeof(DirEntry) == BBX_FLASH_ENTRY_SIZE, "DirEntry size mismatch");

    BbxConfig* config = nullptr;
    SPIClass*  spi    = nullptr;
    int        csPin  = -1;

    bool     flashDetected = false;
    uint32_t flashJedecId  = 0;
    uint32_t flashSize     = 0;   // total bytes
    char     flashName[16] = {0}; // human-readable chip name

    // Active write state
    int       openEntryIndex = -1;       // -1 = no log open
    uint32_t  openStart      = 0;        // byte offset where current log started
    uint32_t  writeOffset    = 0;        // next byte to write in flash
    uint32_t  erasedUpTo     = 0;        // first byte beyond known-erased region
    uint8_t   pageBuf[BBX_FLASH_PAGE_SIZE] = {0};
    uint32_t  pageLen        = 0;

    // SPI helpers
    void csLow();
    void csHigh();
    void cmd(uint8_t opcode);
    void cmdAddr(uint8_t opcode, uint32_t addr);
    void writeEnable();
    void waitBusy(uint32_t timeoutMs = 5000);
    uint8_t readStatus();
    bool readJedecId();
    void decodeJedecId();

    // Storage primitives
    void readBytes(uint32_t addr, uint8_t* buf, uint32_t len);
    void programPage(uint32_t addr, const uint8_t* buf, uint32_t len); // <=256, within one page
    void eraseSector(uint32_t addr);                                   // 4 KB
    void chipErase();

    // Page buffer / log helpers
    bool dirReadEntry(int index, DirEntry* out);
    bool dirWriteEntry(int index, const DirEntry* entry);     // requires erased slot
    bool dirPatchSize(int index, uint32_t finalSize);         // 1->0 patch on already-written entry
    int  dirFindFreeSlot();
    uint32_t dirNextDataOffset();
    void flushPage();
    void ensureErased(uint32_t upToOffset);
};
