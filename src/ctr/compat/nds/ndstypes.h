#pragma once

// Minimal libnds/BlocksDS type header for the native Nintendo 3DS build of
// the Danielpro9 DS/DSi port. The game code keeps its DSi types/macros; the
// hardware layer is reimplemented in src/ctr/ on top of libctru/citro3d.

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BIT(n) (1u << (n))
#define LIBNDS_STRINGIFY(x) LIBNDS_STRINGIFY_(x)
#define LIBNDS_STRINGIFY_(x) #x

// ITCM/DTCM placement attributes are meaningless on the 3DS: compile them
// away so hot functions simply stay in ARM/Thumb code as usual.
#define ITCM_CODE
#define ITCM_FUNC(x) x
#define ITCM_DATA
#define ITCM_DATA_VAR(x) x
#define ITCM_BSS
#define ITCM_BSS_VAR(x) x
#define DTCM_DATA
#define DTCM_DATA_VAR(x) x
#define DTCM_BSS
#define DTCM_BSS_VAR(x) x
#define TWL_CODE
#define TWL_DATA
#define TWL_BSS
#define ARM_CODE
#define THUMB_CODE
#define ALIGN(m) __attribute__((aligned(m)))
#define PACKED __attribute__((packed))
#define packed_struct __attribute__((packed))
#define LIBNDS_DEPRECATED __attribute__((deprecated))
#define LIBNDS_NOINLINE __attribute__((noinline))
#define LIBNDS_ALWAYS_INLINE inline
#define LIBNDS_NORETURN __attribute__((noreturn))
#define LIBNDS_PRINTFLIKE(x, y) __attribute__((format(printf, x, y)))
#define LIBNDS_NONNULL(...)
#define COMPILER_MEMORY_BARRIER() __asm__ __volatile__("" ::: "memory")
#define WARN_UNUSED_RESULT __attribute__((warn_unused_result))

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int8_t s8;
typedef int16_t s16;
typedef int32_t s32;
typedef int64_t s64;

typedef volatile uint8_t vu8;
typedef volatile uint16_t vu16;
typedef volatile uint32_t vu32;
typedef volatile uint64_t vu64;
typedef volatile int8_t vs8;
typedef volatile int16_t vs16;
typedef volatile int32_t vs32;
typedef volatile int64_t vs64;

typedef uint8_t uint8;
typedef uint16_t uint16;
typedef uint32_t uint32;
typedef uint64_t uint64;
typedef int8_t int8;
typedef int16_t int16;
typedef int32_t int32;
typedef int64_t int64;

typedef volatile uint8_t vuint8;
typedef volatile uint16_t vuint16;
typedef volatile uint32_t vuint32;
typedef volatile int8_t vint8;
typedef volatile int16_t vint16;
typedef volatile int32_t vint32;

#ifndef __cplusplus
typedef _Bool bool;
#endif

#ifdef __cplusplus
}
#endif
