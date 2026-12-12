#include "save.h"
#include "../platform/nspire_platform.h"

namespace save {

static long s_fail_after = -1;
void test_fail_after(long bytes) { s_fail_after = bytes; }

const char* result_name(int r) {
    switch (r) {
    case SAVE_OK: return "OK";
    case SAVE_RESTORED_BACKUP: return "RESTORED FROM BACKUP";
    case SAVE_MISSING: return "NO SAVE FILE";
    case SAVE_CORRUPT: return "SAVE FILE DAMAGED";
    case SAVE_OLD_VERSION: return "OLD SAVE FORMAT";
    case SAVE_NEWER_VERSION: return "SAVE FROM NEWER VERSION";
    case SAVE_WRONG_KIND: return "NOT A SAVE OF THIS TYPE";
    case SAVE_IO_ERROR: return "FILE ERROR";
    case SAVE_NO_SPACE: return "NOT ENOUGH STORAGE";
    default: return "?";
    }
}

bool result_ok(int r) { return r == SAVE_OK || r == SAVE_RESTORED_BACKUP; }

static void paths(const char* base, char* live, char* tmp, char* bak, size_t n) {
    char b[64];
    snprintf(b, sizeof b, "%s.sav", base);
    plat::data_path(live, n, b);
    snprintf(b, sizeof b, "%s.tmp", base);
    plat::data_path(tmp, n, b);
    snprintf(b, sizeof b, "%s.bak", base);
    plat::data_path(bak, n, b);
}

static bool file_exists(const char* p) {
    FILE* f = fopen(p, "rb");
    if (!f) return false;
    fclose(f);
    return true;
}

// writes in chunks so a full disk is detected as a short write
static bool write_all(FILE* f, const void* data, uint32_t size) {
    const uint8_t* p = (const uint8_t*)data;
    uint32_t left = size;
    while (left > 0) {
        uint32_t chunk = left > 4096 ? 4096 : left;
        if (s_fail_after >= 0) {
            if ((long)chunk > s_fail_after) {
                if (s_fail_after > 0) fwrite(p, 1, (size_t)s_fail_after, f);
                s_fail_after = -1;
                return false;
            }
            s_fail_after -= (long)chunk;
        }
        if (fwrite(p, 1, chunk, f) != chunk) return false;
        p += chunk;
        left -= chunk;
    }
    return true;
}

// Validates a file and optionally copies its payload out.
static int check_file(const char* path, uint16_t kind, uint16_t version, uint16_t min_version, void* data, uint32_t size,
                      uint16_t* out_version) {
    FILE* f = fopen(path, "rb");
    if (!f) return SAVE_MISSING;
    SaveHeader h;
    if (fread(&h, 1, sizeof h, f) != sizeof h || memcmp(h.magic, "RG32", 4) != 0) {
        fclose(f);
        return SAVE_CORRUPT;
    }
    if (h.kind != kind) { fclose(f); return SAVE_WRONG_KIND; }
    if (h.version > version) { fclose(f); return SAVE_NEWER_VERSION; }
    if (h.version < min_version) { fclose(f); return SAVE_OLD_VERSION; }
    if (h.size != size) { fclose(f); return h.version == version ? SAVE_CORRUPT : SAVE_OLD_VERSION; }
    // read into a scratch buffer first so a bad file never clobbers live data
    uint8_t* buf = (uint8_t*)malloc(size ? size : 1);
    if (!buf) { fclose(f); return SAVE_IO_ERROR; }
    size_t got = fread(buf, 1, size, f);
    fclose(f);
    if (got != size || rg_crc32(buf, size) != h.crc) {
        free(buf);
        return SAVE_CORRUPT;
    }
    if (data) memcpy(data, buf, size);
    free(buf);
    if (out_version) *out_version = h.version;
    return SAVE_OK;
}

int write(const char* base, uint16_t kind, uint16_t version, const void* data, uint32_t size) {
    char live[160], tmp[160], bak[160];
    paths(base, live, tmp, bak, sizeof live);
    SaveHeader h;
    memcpy(h.magic, "RG32", 4);
    h.version = version;
    h.kind = kind;
    h.size = size;
    h.crc = rg_crc32(data, size);
    h.reserved = 0;
    FILE* f = fopen(tmp, "wb");
    if (!f) return SAVE_IO_ERROR;
    bool ok = write_all(f, &h, sizeof h) && write_all(f, data, size);
    if (fclose(f) != 0) ok = false;
    if (!ok) {
        remove(tmp);
        return SAVE_NO_SPACE;
    }
    // read back and verify before touching the live file
    int v = check_file(tmp, kind, version, version, 0, size, 0);
    if (v != SAVE_OK) {
        remove(tmp);
        return v == SAVE_MISSING ? SAVE_IO_ERROR : SAVE_NO_SPACE;
    }
    // rotate: live -> backup, temporary -> live. The TI file system will not
    // rename onto an existing name, so the old backup goes first.
    if (file_exists(live)) {
        if (file_exists(bak)) remove(bak);
        if (rename(live, bak) != 0) {
            remove(tmp);
            return SAVE_IO_ERROR;
        }
    }
    if (rename(tmp, live) != 0) {
        // put the previous file back so nothing is lost
        if (file_exists(bak) && !file_exists(live)) rename(bak, live);
        remove(tmp);
        return SAVE_IO_ERROR;
    }
    return SAVE_OK;
}

int read(const char* base, uint16_t kind, uint16_t version, uint16_t min_version, void* data, uint32_t size,
         uint16_t* out_version) {
    char live[160], tmp[160], bak[160];
    paths(base, live, tmp, bak, sizeof live);
    int r = check_file(live, kind, version, min_version, data, size, out_version);
    if (r == SAVE_OK) return SAVE_OK;
    // version mismatches are reported as-is: the backup is from the same game
    if (r == SAVE_OLD_VERSION || r == SAVE_NEWER_VERSION || r == SAVE_WRONG_KIND) return r;
    int rb = read_backup(base, kind, version, min_version, data, size, out_version);
    return rb == SAVE_RESTORED_BACKUP ? rb : r;
}

int read_backup(const char* base, uint16_t kind, uint16_t version, uint16_t min_version, void* data, uint32_t size,
                uint16_t* out_version) {
    char live[160], tmp[160], bak[160];
    paths(base, live, tmp, bak, sizeof live);
    // A complete temporary file only survives when the power went out between
    // its verification and the final rename, so it is newer than the backup.
    if (check_file(tmp, kind, version, min_version, data, size, out_version) == SAVE_OK) return SAVE_RESTORED_BACKUP;
    if (check_file(bak, kind, version, min_version, data, size, out_version) == SAVE_OK) return SAVE_RESTORED_BACKUP;
    return SAVE_MISSING;
}

bool exists(const char* base) {
    char live[160], tmp[160], bak[160];
    paths(base, live, tmp, bak, sizeof live);
    return file_exists(live) || file_exists(bak) || file_exists(tmp);
}

void remove_all(const char* base) {
    char live[160], tmp[160], bak[160];
    paths(base, live, tmp, bak, sizeof live);
    remove(live);
    remove(tmp);
    remove(bak);
}

} // namespace save
