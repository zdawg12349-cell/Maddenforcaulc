// Robust save files: a fixed header ("RG32" magic, format version, payload
// kind, size, CRC-32) followed by the payload. Writes go to a temporary file
// that is read back and verified before it replaces the live file; the
// previous file is kept as a backup that loading falls back to when the
// live file is missing or damaged.
#pragma once
#include "../common.h"

enum SaveResult {
    SAVE_OK,
    SAVE_RESTORED_BACKUP,   // live file damaged/missing, backup loaded
    SAVE_MISSING,           // no file (first run)
    SAVE_CORRUPT,           // bad magic / size / checksum, no usable backup
    SAVE_OLD_VERSION,       // written by an older, incompatible format
    SAVE_NEWER_VERSION,     // written by a newer version of the game
    SAVE_WRONG_KIND,        // e.g. a settings file renamed to a franchise file
    SAVE_IO_ERROR,          // could not open / rename
    SAVE_NO_SPACE           // short write: storage full
};

enum SaveKind { SK_SETTINGS = 1, SK_FRANCHISE = 2, SK_TEST = 99 };

struct SaveHeader {
    char magic[4];          // 'R','G','3','2'
    uint16_t version;
    uint16_t kind;
    uint32_t size;          // payload bytes
    uint32_t crc;           // CRC-32 of the payload
    uint32_t reserved;
};

namespace save {
const char* result_name(int r);
bool result_ok(int r);
// base: file name without extension, e.g. "RG32_franchise". The live file is
// <base>.sav, the temporary <base>.tmp and the backup <base>.bak (each with
// ".tns" appended on the calculator so they show up in the file browser).
int write(const char* base, uint16_t kind, uint16_t version, const void* data, uint32_t size);
// min_version: oldest format the caller can read (older -> SAVE_OLD_VERSION).
int read(const char* base, uint16_t kind, uint16_t version, uint16_t min_version, void* data, uint32_t size,
         uint16_t* out_version = 0);
// Only the fallbacks (interrupted-save temporary file, then the backup):
// SAVE_RESTORED_BACKUP when one of them is valid, SAVE_MISSING otherwise.
int read_backup(const char* base, uint16_t kind, uint16_t version, uint16_t min_version, void* data, uint32_t size,
                uint16_t* out_version = 0);
bool exists(const char* base);
void remove_all(const char* base);
// Test hooks: fail the next write after n bytes (simulates a full disk).
void test_fail_after(long bytes);
}
