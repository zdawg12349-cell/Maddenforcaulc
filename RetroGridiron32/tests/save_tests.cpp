// Save system (system/save.cpp, settings.cpp, franchise save/load): checksums,
// round trips, missing / truncated / corrupted files, backup recovery, version
// and kind checks, a full disk, interrupted saves, settings sanitising and a
// complete franchise round trip. Runs in build/tests and cleans up after itself.
#include "test_common.h"
#include "system/save.h"
#include "system/settings.h"
#include "system/franchise.h"
#include "platform/nspire_platform.h"

static const char* BASE = "RG32_unittest";

struct Payload {
    uint32_t magic;
    int32_t values[300];
    char text[40];
};

static Payload make_payload(int seed) {
    Payload p;
    memset(&p, 0, sizeof p);
    p.magic = 0xC0FFEE00u + (uint32_t)seed;
    for (int i = 0; i < 300; i++) p.values[i] = i * seed - 77;
    snprintf(p.text, sizeof p.text, "PAYLOAD %d", seed);
    return p;
}

static void file_name(char* out, size_t n, const char* ext) {
    char b[64];
    snprintf(b, sizeof b, "%s.%s", BASE, ext);
    plat::data_path(out, n, b);
}

static long file_size(const char* path) {
    FILE* f = fopen(path, "rb");
    if (!f) return -1;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fclose(f);
    return n;
}

static bool file_exists(const char* path) { return file_size(path) >= 0; }

// overwrites `n` bytes at `offset` of a file
static void poke(const char* path, long offset, const void* data, size_t n) {
    FILE* f = fopen(path, "r+b");
    if (!f) return;
    fseek(f, offset, SEEK_SET);
    fwrite(data, 1, n, f);
    fclose(f);
}

static void truncate_file(const char* path, long keep) {
    FILE* f = fopen(path, "rb");
    if (!f) return;
    static unsigned char buf[8192];
    size_t got = fread(buf, 1, sizeof buf, f);
    fclose(f);
    f = fopen(path, "wb");
    if (!f) return;
    fwrite(buf, 1, (size_t)keep < got ? (size_t)keep : got, f);
    fclose(f);
}

static void copy_file(const char* from, const char* to) {
    FILE* a = fopen(from, "rb");
    FILE* b = fopen(to, "wb");
    if (a && b) {
        char buf[4096];
        size_t n;
        while ((n = fread(buf, 1, sizeof buf, a)) > 0) fwrite(buf, 1, n, b);
    }
    if (a) fclose(a);
    if (b) fclose(b);
}

static int read_payload(Payload& p, uint16_t version = 3, uint16_t min_version = 3) {
    memset(&p, 0, sizeof p);
    return save::read(BASE, SK_TEST, version, min_version, &p, sizeof p);
}

static char g_live[160], g_bak[160], g_tmp[160];

// ------------------------------------------------------------------ basics
TEST(crc32_reference_values) {
    CHECK_EQ(rg_crc32("123456789", 9), 0xCBF43926u);   // the standard CRC-32 check value
    CHECK_EQ(rg_crc32("", 0), 0u);
    // incremental use gives the same result as one pass
    uint32_t part = rg_crc32("12345", 5);
    CHECK_EQ(rg_crc32("6789", 4, part), 0xCBF43926u);
}

TEST(result_names) {
    for (int r = SAVE_OK; r <= SAVE_NO_SPACE; r++) CHECK(strcmp(save::result_name(r), "?") != 0);
    CHECK_STR(save::result_name(1234), "?");
    CHECK(save::result_ok(SAVE_OK));
    CHECK(save::result_ok(SAVE_RESTORED_BACKUP));
    CHECK(!save::result_ok(SAVE_CORRUPT));
    CHECK(!save::result_ok(SAVE_MISSING));
    CHECK_EQ(sizeof(SaveHeader), 20);   // the on-disk header layout is fixed
}

TEST(missing_file) {
    save::remove_all(BASE);
    CHECK(!save::exists(BASE));
    Payload p;
    CHECK_EQ(read_payload(p), SAVE_MISSING);
}

TEST(round_trip) {
    save::remove_all(BASE);
    Payload a = make_payload(1), b;
    CHECK_EQ(save::write(BASE, SK_TEST, 3, &a, sizeof a), SAVE_OK);
    CHECK(save::exists(BASE));
    uint16_t ver = 0;
    memset(&b, 0, sizeof b);
    CHECK_EQ(save::read(BASE, SK_TEST, 3, 3, &b, sizeof b, &ver), SAVE_OK);
    CHECK(memcmp(&a, &b, sizeof a) == 0);
    CHECK_EQ(ver, 3);
    CHECK_EQ(file_size(g_live), (long)(sizeof(SaveHeader) + sizeof(Payload)));
    CHECK(!file_exists(g_tmp));   // the temporary file is gone after a good save
    // on the calculator every file gets ".tns" so it shows up in the file browser
    CHECK(strstr(g_live, ".sav.tns") != 0);
}

TEST(second_save_keeps_a_backup) {
    save::remove_all(BASE);
    Payload a = make_payload(1), b = make_payload(2), r;
    CHECK_EQ(save::write(BASE, SK_TEST, 3, &a, sizeof a), SAVE_OK);
    CHECK(!file_exists(g_bak));
    CHECK_EQ(save::write(BASE, SK_TEST, 3, &b, sizeof b), SAVE_OK);
    CHECK(file_exists(g_bak));
    CHECK_EQ(read_payload(r), SAVE_OK);
    CHECK(memcmp(&r, &b, sizeof b) == 0);
    // the backup holds the previous save
    save::remove_all("RG32_unittest_b");
    char other[160];
    plat::data_path(other, sizeof other, "RG32_unittest_b.sav");
    copy_file(g_bak, other);
    CHECK_EQ(save::read("RG32_unittest_b", SK_TEST, 3, 3, &r, sizeof r), SAVE_OK);
    CHECK(memcmp(&r, &a, sizeof a) == 0);
    save::remove_all("RG32_unittest_b");
}

// -------------------------------------------------------- damaged files
TEST(corrupted_payload_falls_back_to_the_backup) {
    save::remove_all(BASE);
    Payload a = make_payload(1), b = make_payload(2), r;
    save::write(BASE, SK_TEST, 3, &a, sizeof a);
    save::write(BASE, SK_TEST, 3, &b, sizeof b);
    unsigned char junk = 0x5A;
    poke(g_live, sizeof(SaveHeader) + 100, &junk, 1);
    CHECK_EQ(read_payload(r), SAVE_RESTORED_BACKUP);
    CHECK(memcmp(&r, &a, sizeof a) == 0);   // the previous good save
    // with no backup the damage is reported and nothing is copied out
    remove(g_bak);
    Payload untouched = make_payload(9);
    r = untouched;
    CHECK_EQ(save::read(BASE, SK_TEST, 3, 3, &r, sizeof r), SAVE_CORRUPT);
    CHECK(memcmp(&r, &untouched, sizeof r) == 0);
}

TEST(truncated_and_garbage_files) {
    save::remove_all(BASE);
    Payload a = make_payload(4), r;
    save::write(BASE, SK_TEST, 3, &a, sizeof a);
    truncate_file(g_live, sizeof(SaveHeader) + 10);
    CHECK_EQ(read_payload(r), SAVE_CORRUPT);
    truncate_file(g_live, 6);   // not even a header
    CHECK_EQ(read_payload(r), SAVE_CORRUPT);
    truncate_file(g_live, 0);   // empty file
    CHECK_EQ(read_payload(r), SAVE_CORRUPT);
    // a file that is something else entirely
    FILE* f = fopen(g_live, "wb");
    for (int i = 0; i < 2000; i++) fputc((i * 37) & 0xFF, f);
    fclose(f);
    CHECK_EQ(read_payload(r), SAVE_CORRUPT);
    // a header whose size field lies
    save::remove_all(BASE);
    save::write(BASE, SK_TEST, 3, &a, sizeof a);
    uint32_t big = 0x7FFFFFFF;
    poke(g_live, 8, &big, 4);
    CHECK_EQ(read_payload(r), SAVE_CORRUPT);
}

TEST(damaged_header_checksum) {
    save::remove_all(BASE);
    Payload a = make_payload(5), r;
    save::write(BASE, SK_TEST, 3, &a, sizeof a);
    uint32_t crc = 0;
    poke(g_live, 12, &crc, 4);
    CHECK_EQ(read_payload(r), SAVE_CORRUPT);
    char bad[4] = {'X', 'G', '3', '2'};
    save::write(BASE, SK_TEST, 3, &a, sizeof a);
    remove(g_bak);
    poke(g_live, 0, bad, 4);
    CHECK_EQ(read_payload(r), SAVE_CORRUPT);
}

// ---------------------------------------------------------- versions / kinds
TEST(version_and_kind_checks) {
    save::remove_all(BASE);
    Payload a = make_payload(6), r;
    // written by a newer version of the game
    save::write(BASE, SK_TEST, 7, &a, sizeof a);
    CHECK_EQ(read_payload(r, 3, 3), SAVE_NEWER_VERSION);
    // written by an older, unsupported format
    save::remove_all(BASE);
    save::write(BASE, SK_TEST, 1, &a, sizeof a);
    CHECK_EQ(read_payload(r, 3, 2), SAVE_OLD_VERSION);
    // an older format that is still supported loads, and reports its version
    save::remove_all(BASE);
    save::write(BASE, SK_TEST, 2, &a, sizeof a);
    uint16_t v = 0;
    CHECK_EQ(save::read(BASE, SK_TEST, 3, 2, &r, sizeof r, &v), SAVE_OK);
    CHECK_EQ(v, 2);
    // an older format with a different payload size
    save::remove_all(BASE);
    save::write(BASE, SK_TEST, 2, &a, sizeof a - 40);
    CHECK_EQ(read_payload(r, 3, 2), SAVE_OLD_VERSION);
    // same version, wrong size: damaged
    save::remove_all(BASE);
    save::write(BASE, SK_TEST, 3, &a, sizeof a - 40);
    CHECK_EQ(read_payload(r), SAVE_CORRUPT);
    // another kind of save renamed to this name
    save::remove_all(BASE);
    save::write(BASE, SK_SETTINGS, 3, &a, sizeof a);
    CHECK_EQ(read_payload(r), SAVE_WRONG_KIND);
    // version problems are never "fixed" by silently loading the backup
    save::remove_all(BASE);
    save::write(BASE, SK_TEST, 3, &a, sizeof a);
    save::write(BASE, SK_TEST, 9, &a, sizeof a);
    CHECK_EQ(read_payload(r), SAVE_NEWER_VERSION);
}

// ------------------------------------------------------- storage problems
TEST(full_disk_never_damages_the_existing_save) {
    save::remove_all(BASE);
    Payload a = make_payload(7), b = make_payload(8), r;
    CHECK_EQ(save::write(BASE, SK_TEST, 3, &a, sizeof a), SAVE_OK);
    static const long fail_at[5] = {0, 10, 20, 500, (long)sizeof(Payload)};
    for (int i = 0; i < 5; i++) {
        save::test_fail_after(fail_at[i]);
        CHECK_EQ(save::write(BASE, SK_TEST, 3, &b, sizeof b), SAVE_NO_SPACE);
        CHECK(!file_exists(g_tmp));       // the partial file is removed
        CHECK_EQ(read_payload(r), SAVE_OK);
        CHECK(memcmp(&r, &a, sizeof a) == 0);   // the old save is intact
    }
    // the hook is one-shot: the next save works
    CHECK_EQ(save::write(BASE, SK_TEST, 3, &b, sizeof b), SAVE_OK);
    CHECK_EQ(read_payload(r), SAVE_OK);
    CHECK(memcmp(&r, &b, sizeof b) == 0);
}

TEST(interrupted_save_is_recovered) {
    // power lost after the old file became the backup but before the new one
    // was renamed into place: the verified temporary file is still usable
    save::remove_all(BASE);
    Payload a = make_payload(10), b = make_payload(12), r;
    save::write(BASE, SK_TEST, 3, &a, sizeof a);
    copy_file(g_live, g_tmp);
    remove(g_live);
    CHECK(save::exists(BASE));   // the game offers to continue
    CHECK_EQ(read_payload(r), SAVE_RESTORED_BACKUP);
    CHECK(memcmp(&r, &a, sizeof a) == 0);
    // with both a backup (older) and a verified temporary file (newer), the newer wins
    save::remove_all(BASE);
    save::write(BASE, SK_TEST, 3, &a, sizeof a);
    save::write(BASE, SK_TEST, 3, &b, sizeof b);   // live = b, backup = a
    copy_file(g_live, g_tmp);
    remove(g_live);
    CHECK_EQ(read_payload(r), SAVE_RESTORED_BACKUP);
    CHECK(memcmp(&r, &b, sizeof b) == 0);
    // a damaged temporary file is ignored in favour of the backup
    unsigned char junk = 0x33;
    poke(g_tmp, sizeof(SaveHeader) + 7, &junk, 1);
    CHECK_EQ(read_payload(r), SAVE_RESTORED_BACKUP);
    CHECK(memcmp(&r, &a, sizeof a) == 0);
    // live file missing but a backup exists
    save::remove_all(BASE);
    save::write(BASE, SK_TEST, 3, &a, sizeof a);
    save::write(BASE, SK_TEST, 3, &a, sizeof a);
    remove(g_live);
    CHECK(save::exists(BASE));
    CHECK_EQ(read_payload(r), SAVE_RESTORED_BACKUP);
}

TEST(remove_all_cleans_up) {
    Payload a = make_payload(11);
    save::write(BASE, SK_TEST, 3, &a, sizeof a);
    save::write(BASE, SK_TEST, 3, &a, sizeof a);
    save::remove_all(BASE);
    CHECK(!file_exists(g_live) && !file_exists(g_bak) && !file_exists(g_tmp));
    CHECK(!save::exists(BASE));
}

// ---------------------------------------------------------------- settings
TEST(settings_defaults_round_trip_and_sanitising) {
    save::remove_all("RG32_settings");
    CHECK_EQ(settings_load(), SAVE_MISSING);
    // defaults: PLAY NOW and FRANCHISE have separate quarter lengths
    CHECK_EQ(g_qtr_minutes[g_settings.qtr_index], 3);
    CHECK_EQ(g_qtr_minutes[g_settings.fr_qtr_index], 4);
    CHECK_EQ(g_settings.difficulty, 1);
    static const int minutes[9] = {1, 2, 3, 4, 5, 6, 8, 10, 12};
    for (int i = 0; i < 9; i++) CHECK_EQ(qtr_seconds(i), minutes[i] * 60);
    CHECK_EQ(qtr_seconds(-5), 60);
    CHECK_EQ(qtr_seconds(99), 720);
    g_settings.qtr_index = 8;
    g_settings.difficulty = 2;
    g_settings.home_team = 30;
    CHECK_EQ(settings_save(), SAVE_OK);
    settings_defaults(g_settings);
    CHECK_EQ(settings_load(), SAVE_OK);
    CHECK_EQ(g_settings.qtr_index, 8);
    CHECK_EQ(g_settings.difficulty, 2);
    CHECK_EQ(g_settings.home_team, 30);
    // out-of-range values in an otherwise valid file are repaired on load
    g_settings.difficulty = 77;
    g_settings.qtr_index = 200;
    g_settings.home_team = 99;
    g_settings.quality = 9;
    settings_save();
    settings_load();
    CHECK(g_settings.difficulty <= 2);
    CHECK(g_settings.qtr_index <= 8);
    CHECK(g_settings.home_team < 32);
    CHECK(g_settings.quality <= 2);
    // a damaged settings file means defaults, never a crash
    char live[160];
    plat::data_path(live, sizeof live, "RG32_settings.sav");
    save::remove_all("RG32_settings");
    FILE* f = fopen(live, "wb");
    fputs("not a save file", f);
    fclose(f);
    CHECK_EQ(settings_load(), SAVE_CORRUPT);
    CHECK_EQ(g_settings.difficulty, 1);
    CHECK_EQ(g_settings.fr_qtr_index, 3);
    save::remove_all("RG32_settings");
}

// --------------------------------------------------------------- franchise
TEST(franchise_round_trip) {
    fr_delete_save();
    CHECK(!fr_save_exists());
    CHECK(fr_alloc());
    Franchise& F = *g_fr;
    fr_new(F, 12, 777);
    for (int w = 0; w < 4; w++) {
        fr_sim_week(F, true);
        fr_advance(F);
    }
    CHECK_EQ(F.week, 4);
    CHECK_EQ(fr_save(F), SAVE_OK);
    CHECK(fr_save_exists());
    Franchise* copy = (Franchise*)malloc(sizeof(Franchise));
    CHECK(copy != 0);
    if (copy) {
        memset(copy, 0, sizeof *copy);
        CHECK_EQ(fr_load(*copy), SAVE_OK);
        CHECK(memcmp(copy, &F, sizeof F) == 0);
        CHECK(fr_sane(*copy));
        // the season continues from the loaded copy exactly as from the original
        fr_sim_week(F, true);
        fr_sim_week(*copy, true);
        CHECK(memcmp(copy->rec, F.rec, sizeof F.rec) == 0);
        free(copy);
    }
    fr_free();
}

TEST(franchise_with_bad_contents_is_rejected) {
    CHECK(fr_alloc());
    Franchise& F = *g_fr;
    fr_new(F, 3, 31);
    // each damage keeps a valid checksum (it is written through the save
    // system) but would crash the game: fr_load must refuse it
    for (int k = 0; k < 9; k++) {
        fr_new(F, 3, 31);
        switch (k) {
        case 0: F.user_team = 40; break;
        case 1: F.league.rosters[7].ids[0] = 60000; break;
        case 2: F.league.nplayers = MAX_PLAYERS + 5; break;
        case 3: F.games[100].home = 200; break;
        case 4: F.seeds[1][2] = -9; break;
        case 5: F.draft_order[4] = 99; break;
        case 6: memset(F.news[3], 'A', sizeof F.news[3]); break;
        case 7: F.qtr_index = 44; break;
        default: F.league.players[10].pos = 77; break;
        }
        CHECK(!fr_sane(F));
        CHECK_EQ(save::write("RG32_franchise", SK_FRANCHISE, FR_VERSION, &F, sizeof F), SAVE_OK);
        // only the damaged file exists: no backup to fall back to
        char bak[160];
        plat::data_path(bak, sizeof bak, "RG32_franchise.bak");
        remove(bak);
        int r = fr_load(F);
        CHECK_EQ(r, SAVE_CORRUPT);
    }
    // a damaged save written over a good one: the good one comes back
    fr_delete_save();
    fr_new(F, 3, 31);
    CHECK_EQ(fr_save(F), SAVE_OK);
    F.user_team = 77;
    CHECK_EQ(save::write("RG32_franchise", SK_FRANCHISE, FR_VERSION, &F, sizeof F), SAVE_OK);
    CHECK_EQ(fr_load(F), SAVE_RESTORED_BACKUP);
    CHECK_EQ(F.user_team, 3);
    CHECK(fr_sane(F));
    fr_free();
    fr_delete_save();
    CHECK(!fr_save_exists());
}

TEST(franchise_struct_size_is_stable) {
    // the save format depends on the exact layout; any change needs FR_VERSION + 1
    CHECK_EQ(sizeof(Player), 50);
    CHECK_EQ(sizeof(League), 79544);
    CHECK_EQ(sizeof(Franchise), 170888);
    CHECK_EQ(sizeof(Settings), 39);
}

static int run_all() {
    file_name(g_live, sizeof g_live, "sav");
    file_name(g_bak, sizeof g_bak, "bak");
    file_name(g_tmp, sizeof g_tmp, "tmp");
    int r = rgtest::run("save_tests");
    save::remove_all(BASE);
    save::test_fail_after(-1);
    return r;
}

int main() { return run_all(); }
