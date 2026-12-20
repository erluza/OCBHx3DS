#pragma once
#include <nds/ndstypes.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef void (*ExceptionHandler)(void);
static inline void setExceptionHandler(ExceptionHandler) {}
static inline void defaultExceptionHandler(void) {}
#ifdef __cplusplus
}
#endif
