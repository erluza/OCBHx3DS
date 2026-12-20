#pragma once
#ifdef __cplusplus
extern "C" {
#endif
// 3DS storage is mounted through libctru's fsInit/sdmc; these are kept so any
// remaining libnds-include sites still compile.
static inline bool fatInitDefault(void) { return true; }
static inline bool fatInit(unsigned int, bool) { return true; }
static inline void fatMountSimple(const char *, const char *) {}
#ifdef __cplusplus
}
#endif
