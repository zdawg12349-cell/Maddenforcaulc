// RETRO GRIDIRON 32 - shared utilities
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define RG_VERSION_STR "1.0.0"
#define RG_TITLE "RETRO GRIDIRON 32"

#define SCREEN_W 320
#define SCREEN_H 240

// Debug builds (make debug, -DRG_DEBUG) check invariants while the game runs and
// show the first failure on screen; release builds compile the checks away.
#ifdef RG_DEBUG
void rg_debug_fail(const char* file, int line, const char* expr);
const char* rg_debug_message();   // first failed check, 0 if none
#define RG_CHECK(e) ((e) ? (void)0 : rg_debug_fail(__FILE__, __LINE__, #e))
#else
#define RG_CHECK(e) ((void)0)
#endif

template <typename T> static inline T rg_min(T a, T b) { return a < b ? a : b; }
template <typename T> static inline T rg_max(T a, T b) { return a > b ? a : b; }
template <typename T> static inline T rg_clamp(T v, T lo, T hi) { return v < lo ? lo : (v > hi ? hi : v); }
template <typename T> static inline T rg_abs(T v) { return v < 0 ? -v : v; }
template <typename T> static inline void rg_swap(T& a, T& b) { T t = a; a = b; b = t; }

static const float RG_PI = 3.14159265f;

// Deterministic small RNG (xorshift32). Used everywhere so games and the
// franchise are reproducible from a seed (important for tests).
struct Rng {
    uint32_t s;
    explicit Rng(uint32_t seed = 0x1234567u) : s(seed ? seed : 0x9E3779B9u) {}
    uint32_t next() { uint32_t x = s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; s = x; return x; }
    int range(int lo, int hi) { return lo + (int)(next() % (uint32_t)(hi - lo + 1)); } // inclusive
    float unit() { return (next() >> 8) * (1.0f / 16777216.0f); }                    // [0,1)
    float frange(float lo, float hi) { return lo + (hi - lo) * unit(); }
    bool chance(float p) { return unit() < p; }
    float gauss() { return (unit() + unit() + unit() + unit() - 2.0f) * 0.866f; }     // ~N(0,0.5)
};

struct Vec2 {
    float x, y;
    Vec2() : x(0), y(0) {}
    Vec2(float a, float b) : x(a), y(b) {}
    Vec2 operator+(const Vec2& o) const { return Vec2(x + o.x, y + o.y); }
    Vec2 operator-(const Vec2& o) const { return Vec2(x - o.x, y - o.y); }
    Vec2 operator*(float s) const { return Vec2(x * s, y * s); }
    Vec2& operator+=(const Vec2& o) { x += o.x; y += o.y; return *this; }
    Vec2& operator-=(const Vec2& o) { x -= o.x; y -= o.y; return *this; }
    float len() const { return sqrtf(x * x + y * y); }
    float len2() const { return x * x + y * y; }
    float dot(const Vec2& o) const { return x * o.x + y * o.y; }
    Vec2 norm() const { float l = len(); return l > 1e-5f ? Vec2(x / l, y / l) : Vec2(0, 0); }
};

struct Vec3f {
    float x, y, z;
    Vec3f() : x(0), y(0), z(0) {}
    Vec3f(float a, float b, float c) : x(a), y(b), z(c) {}
    Vec3f operator+(const Vec3f& o) const { return Vec3f(x + o.x, y + o.y, z + o.z); }
    Vec3f operator-(const Vec3f& o) const { return Vec3f(x - o.x, y - o.y, z - o.z); }
    Vec3f operator*(float s) const { return Vec3f(x * s, y * s, z * s); }
    float len() const { return sqrtf(x * x + y * y + z * z); }
    Vec3f norm() const { float l = len(); return l > 1e-6f ? Vec3f(x / l, y / l, z / l) : Vec3f(0, 0, 1); }
    Vec3f cross(const Vec3f& o) const { return Vec3f(y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x); }
    float dot(const Vec3f& o) const { return x * o.x + y * o.y + z * o.z; }
};

static inline float rg_wrap_angle(float a) {
    while (a > RG_PI) a -= 2 * RG_PI;
    while (a < -RG_PI) a += 2 * RG_PI;
    return a;
}
static inline float rg_lerp(float a, float b, float t) { return a + (b - a) * t; }
static inline float rg_approach(float v, float target, float step) {
    if (v < target) return v + step > target ? target : v + step;
    return v - step < target ? target : v - step;
}

// RGB565 color helpers
static constexpr inline uint16_t rgb565(int r, int g, int b) {
    return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | ((b & 0xF8) >> 3));
}
static inline int c565_r(uint16_t c) { return (c >> 8) & 0xF8; }
static inline int c565_g(uint16_t c) { return (c >> 3) & 0xFC; }
static inline int c565_b(uint16_t c) { return (c << 3) & 0xF8; }
// scale color brightness by s/256 (s may exceed 256 up to 384 to brighten)
static inline uint16_t c565_scale(uint16_t c, int s) {
    int r = (c565_r(c) * s) >> 8, g = (c565_g(c) * s) >> 8, b = (c565_b(c) * s) >> 8;
    return rgb565(r > 255 ? 255 : r, g > 255 ? 255 : g, b > 255 ? 255 : b);
}
static inline uint16_t c565_mix(uint16_t a, uint16_t b, int t /*0..256*/) {
    int r = c565_r(a) + (((c565_r(b) - c565_r(a)) * t) >> 8);
    int g = c565_g(a) + (((c565_g(b) - c565_g(a)) * t) >> 8);
    int bl = c565_b(a) + (((c565_b(b) - c565_b(a)) * t) >> 8);
    return rgb565(r, g, bl);
}

uint32_t rg_crc32(const void* data, size_t len, uint32_t crc = 0);
