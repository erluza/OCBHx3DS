#pragma once

// libnds fixed-point helpers used by the DSi port. Values are 20.12 fixed
// point (1.0 == 4096), texture coords are 12.4, vertex components are 4.12,
// normals 1.9/0.10. Everything here is plain C++ so it also works on the
// ARM11 (which has a real FPU).

#include <cmath>
#include <cstdint>
#include <nds/ndstypes.h>

#define DEGREES_IN_CIRCLE 32768
#define inttof32(n) ((int)((n) << 12))
#define floattof32(n) ((int)((n) * 4096.0f))
#define f32toint(n) ((int)((n) >> 12))
#define inttot16(n) ((t16)((n) << 4))
#define f32tot16(n) ((t16)((n) >> 8))
#define inttov16(n) ((v16)((n) << 12))
#define f32tov16(n) ((v16)(n))
#define floattov16(n) ((v16)((n) * 4096.0f))
#define floattot16(n) ((t16)((n) * 16.0f))
#define floattov10(n) (((n) > 0.998f) ? (v10)0x1FF : (v10)((n) * 512.0f))
#define intto12d3(n) ((fixed12d3)((n) << 3))
#define floatto12d3(n) ((fixed12d3)((n) * 8.0f))
#define VERTEX_PACK(x, y) ((u32)(((x) & 0xFFFF) | ((y) << 16)))
#define TEXTURE_PACK(u, v) ((u32)(((u) & 0xFFFF) | ((v) << 16)))
#define NORMAL_PACK(x, y, z) ((u32)(((x) & 0x3FF) | (((y) & 0x3FF) << 10) | ((z) << 20)))

typedef short t16;
typedef short v16;
typedef short v10;
typedef uint16_t fixed12d3;
typedef uint16_t rgb;

typedef struct m3x3 { int m[9]; } m3x3;
typedef struct m4x4 { int m[16]; } m4x4;
typedef struct m4x3 { int m[12]; } m4x3;
typedef struct GLvector { int x, y, z; } GLvector;

static inline int mulf32(int a, int b) { return (int)(((int64_t)a * (int64_t)b) >> 12); }
static inline int divf32(int a, int b) { return b ? (int)(((int64_t)a << 12) / b) : 0; }
namespace ctr_div { inline int &num() { static int n = 0; return n; } inline int &den() { static int d = 1; return d; } }
static inline void div32_asynch(int num, int den) { ctr_div::num() = num; ctr_div::den() = den ? den : 1; }
static inline int div32_result(void) { return ctr_div::num() / ctr_div::den(); }
static inline int div32(int a, int b) { return b ? a / b : 0; }
static inline int sqrtf32(int a) { return (a <= 0) ? 0 : (int)(std::sqrt((double)a / 4096.0) * 4096.0); }
static inline int sinLerp(int angle)
{
    // libnds angles: 32768 == 360 degrees, result is 20.12 fixed point.
    const double rad = (double)angle * (2.0 * 3.14159265358979323846 / 32768.0);
    return (int)(std::sin(rad) * 4096.0);
}
static inline int cosLerp(int angle)
{
    const double rad = (double)angle * (2.0 * 3.14159265358979323846 / 32768.0);
    return (int)(std::cos(rad) * 4096.0);
}
static inline u32 sqrt64(u64 value)
{
    u64 result = 0, bit = 1ull << 62;
    while (bit > value) bit >>= 2;
    while (bit != 0)
    {
        if (value >= result + bit) { value -= result + bit; result = (result >> 1) + bit; }
        else result >>= 1;
        bit >>= 2;
    }
    return (u32)result;
}
