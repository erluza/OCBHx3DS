#pragma once

// Bridge between the plain-C++ 3DS port layer (ctr_platform.cpp,
// ctr_gl_shim.cpp) and the libctru-facing system TU (ctr_system3ds.cpp).
// Kept free of both libnds and libctru headers so the two namespaces never
// collide on KEY_*/consoleInit/etc.

#include <cstddef>
#include <cstdint>

struct CtrHidState
{
    std::uint32_t keys;      // libnds KEY_* bit layout (A=1, B=2, ... TOUCH=1<<12)
    int touchX;              // 256x192 logical bottom-screen coordinates
    int touchY;
    bool touching;
    bool exitRequested;
};

// ---- libctru system side (ctr_system3ds.cpp) -------------------------------
bool ctrSysInit();
void ctrSysShutdown();
std::uint64_t ctrSystemMicros();
void ctrSystemPoll(CtrHidState *out);
void ctrSystemWaitVBlank();
bool ctrSystemMakeDirs(const char *path);
void ctrSystemDebugPrint(const char *text);
bool ctrSystemFileExists(const char *path);

// ---- GL/renderer shim hooks (ctr_gl_shim.cpp) ------------------------------
void ctrGlInitState();
void ctrGlSetColor3f(float r, float g, float b);
void ctrGlSetNormal3f(float x, float y, float z);
void ctrGlClearState(unsigned int mask);
void ctrGlFlushState();
void ctrGlSetFogParam(int which, float value); // 0 density, 1 start, 2 end
void ctrGlSetFogMode(int mode);                // 0 exp, 1 exp2, 2 linear, 3 eye-radial
void ctrGlSetFogColor(float r, float g, float b);
void ctrGlSetFogFrustum(float nearValue, float farValue);
bool ctrGlMatrixError();
// Upload an uncompressed RGBA8 image straight to the PICA200 texture store
// (native 3DS quality path: no DS 15-bit/palette quantization).
bool ctrGlUploadTextureRgba(int name, int width, int height, const unsigned char *rgba, bool clamp, bool blur);

// ---- bottom 2D canvas -> 320x240 RGBA8 (ctr_platform.cpp) -------------------
bool ctrPlatformRenderBottom(std::uint8_t *rgba320x240);

// ---- storage helpers (ctr_platform.cpp) ------------------------------------
const char *dsiGetSaveDir();
