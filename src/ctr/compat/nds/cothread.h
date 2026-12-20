#pragma once
#include <nds/ndstypes.h>
#ifdef __cplusplus
extern "C" {
#endif
static inline void cothread_yield(void) {}
static inline void cothread_yield_irq(int) {}
#ifdef __cplusplus
}
#endif
