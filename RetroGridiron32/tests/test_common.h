// Minimal self-contained test harness for the RETRO GRIDIRON 32 unit tests.
// Every test file defines its tests with TEST(name) { ... CHECK(...) ... } and
// ends with RG_TEST_MAIN("suite name"). Builds on the computer (make test) and
// under an emulated ARM926 (make test-arm) with no external framework.
#pragma once
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace rgtest {

struct Case {
    const char* name;
    void (*fn)();
};

inline Case* cases() {
    static Case c[128];
    return c;
}
inline int& ncases() {
    static int n = 0;
    return n;
}
inline int& checks() {
    static int n = 0;
    return n;
}
inline int& failures() {
    static int n = 0;
    return n;
}
inline const char*& current() {
    static const char* s = "";
    return s;
}

struct Reg {
    Reg(const char* name, void (*fn)()) {
        if (ncases() < 128) {
            cases()[ncases()].name = name;
            cases()[ncases()].fn = fn;
            ncases()++;
        }
    }
};

inline bool report(bool ok, const char* file, int line, const char* expr) {
    checks()++;
    if (!ok) {
        failures()++;
        printf("  FAIL [%s] %s:%d: %s\n", current(), file, line, expr);
    }
    return ok;
}

inline int run(const char* suite) {
    int failed_tests = 0;
    for (int i = 0; i < ncases(); i++) {
        current() = cases()[i].name;
        int before = failures();
        cases()[i].fn();
        if (failures() != before) failed_tests++;
    }
    printf("%-24s %3d tests  %5d checks  %s\n", suite, ncases(), checks(),
           failures() ? "FAILED" : "ok");
    if (failures()) printf("%-24s %d failing check(s) in %d test(s)\n", suite, failures(), failed_tests);
    return failures() ? 1 : 0;
}

}  // namespace rgtest

#define TEST(name)                                          \
    static void name();                                     \
    static rgtest::Reg reg_##name(#name, name);             \
    static void name()

#define CHECK(expr) rgtest::report((expr) ? true : false, __FILE__, __LINE__, #expr)

// numeric comparisons print both values on failure
#define CHECK_EQ(a, b)                                                                              \
    do {                                                                                            \
        long va_ = (long)(a), vb_ = (long)(b);                                                      \
        if (!rgtest::report(va_ == vb_, __FILE__, __LINE__, #a " == " #b))                          \
            printf("        %s = %ld, %s = %ld\n", #a, va_, #b, vb_);                               \
    } while (0)

#define CHECK_NEAR(a, b, eps)                                                                       \
    do {                                                                                            \
        double va_ = (double)(a), vb_ = (double)(b);                                                \
        if (!rgtest::report(fabs(va_ - vb_) <= (double)(eps), __FILE__, __LINE__, #a " ~= " #b))    \
            printf("        %s = %.5f, %s = %.5f (tolerance %.5f)\n", #a, va_, #b, vb_, (double)(eps)); \
    } while (0)

#define CHECK_STR(a, b)                                                                             \
    do {                                                                                            \
        const char* sa_ = (a);                                                                      \
        const char* sb_ = (b);                                                                      \
        if (!rgtest::report(strcmp(sa_, sb_) == 0, __FILE__, __LINE__, #a " == " #b))              \
            printf("        \"%s\" vs \"%s\"\n", sa_, sb_);                                         \
    } while (0)

#define RG_TEST_MAIN(suite) \
    int main() { return rgtest::run(suite); }
