#pragma once

// libnds hardware system counter shim. The game's timing code expects ticks at
// BUS_CLOCK/64 (523655 Hz); src/ctr/ctr_platform.cpp backs them with the 3DS
// monotonic clock, so every existing conversion formula stays valid.

#include <nds/ndstypes.h>

#ifndef BUS_CLOCK
#define BUS_CLOCK 33513982u
#endif

#ifdef __cplusplus
extern "C" {
#endif

void systemCounterSetup(void);
u64 systemCounterGetTicks(void);
u32 systemCounterTicksToMsec(u32 ticks);
u32 systemCounterTicksToUsec(u32 ticks);
u32 systemCounterCountDown(u32 start, bool restart);

static inline u64 systemCounterUsecToTicks(u64 us)
{
    return (us * (BUS_CLOCK / 64u)) / 1000000ull;
}
static inline u64 systemCounterMsecToTicks(u64 ms)
{
    return (ms * (BUS_CLOCK / 64u)) / 1000ull;
}

#ifdef __cplusplus
}
#endif
