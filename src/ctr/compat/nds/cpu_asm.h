#pragma once
#include <nds/ndstypes.h>
#ifdef __cplusplus
extern "C" {
#endif
static inline void cpuStartTiming(int) {}
static inline u32 cpuEndTiming(void) { return 0; }
static inline void cpuSleep(void) {}
#ifdef __cplusplus
}
#endif
