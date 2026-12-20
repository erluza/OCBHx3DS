// ctr_system3ds.cpp -- libctru-facing half of the 3DS platform layer.
// Only this file includes <3ds.h>; the rest of the port talks to it through
// ctr_bridge.h so libctru's KEY_*/consoleInit names never collide with the
// libnds compatibility shim.

#include "ctr/ctr_bridge.h"

#include <3ds.h>

#include <cstdio>
#include <cstring>
#include <cstdint>
#include <sys/stat.h>
#include <sys/types.h>

namespace
{
bool g_gfxReady = false;
bool g_fsReady = false;
bool g_aptReady = false;
u64 g_tickBase = 0;
u64 g_timeBaseUs = 0;
u32 g_vblankCount = 0;

u32 mapKeys(u32 k)
{
    // libnds KEYPAD_BITS layout: A=1, B=2, SELECT=4, START=8, RIGHT=16,
    // LEFT=32, UP=64, DOWN=128, R=256, L=512, X=1024, Y=2048, TOUCH=4096.
    u32 out = 0;
    if (k & KEY_A)      out |= 1u << 0;
    if (k & KEY_B)      out |= 1u << 1;
    if (k & KEY_SELECT) out |= 1u << 2;
    if (k & KEY_START)  out |= 1u << 3;
    if (k & KEY_RIGHT)  out |= 1u << 4;
    if (k & KEY_LEFT)   out |= 1u << 5;
    if (k & KEY_UP)     out |= 1u << 6;
    if (k & KEY_DOWN)   out |= 1u << 7;
    if (k & KEY_R)      out |= 1u << 8;
    if (k & KEY_L)      out |= 1u << 9;
    if (k & KEY_X)      out |= 1u << 10;
    if (k & KEY_Y)      out |= 1u << 11;
    // Circle Pad acts as a D-pad as well (the DSi port's movement/navigation
    // input is D-pad shaped; an Old 3DS has no C-stick, but the pad works as
    // a comfortable digital direction source).
    if (k & KEY_CPAD_RIGHT) out |= 1u << 4;
    if (k & KEY_CPAD_LEFT)  out |= 1u << 5;
    if (k & KEY_CPAD_UP)    out |= 1u << 6;
    if (k & KEY_CPAD_DOWN)  out |= 1u << 7;
    return out;
}
}

bool ctrSysInit()
{
    if (!g_gfxReady)
    {
        gfxInitDefault();
        gfxSetDoubleBuffering(GFX_TOP, true);
        gfxSetDoubleBuffering(GFX_BOTTOM, false);
        consoleInit(GFX_BOTTOM, nullptr);
        g_gfxReady = true;
    }
    if (!g_fsReady)
    {
        Result r = fsInit();
        g_fsReady = R_SUCCEEDED(r);
    }
    // New 3DS 804 MHz boost only on real New hardware (APT_CheckNew3DS fails
    // safe in emulators that do not implement the PTM command).
    bool isNew = false;
    if (R_SUCCEEDED(APT_CheckNew3DS(&isNew)) && isNew)
        osSetSpeedupEnable(true);
    // Give worker threads a share of core 1 if they exist (harmless on Old).
    APT_SetAppCpuTimeLimit(80);
    g_aptReady = true;
    g_tickBase = svcGetSystemTick();
    g_timeBaseUs = osGetTime() * 1000ull;
    return g_gfxReady;
}

void ctrSysShutdown()
{
    if (g_fsReady)
    {
        fsExit();
        g_fsReady = false;
    }
    if (g_gfxReady)
    {
        gfxExit();
        g_gfxReady = false;
    }
}

std::uint64_t ctrSystemMicros()
{
    // 3DS system tick is 268.111856 MHz. Double multiply + add keeps
    // sub-microsecond resolution for the budget timers (accurate to << 1 us).
    const u64 ticks = svcGetSystemTick();
    const u64 elapsedTicks = ticks - g_tickBase;
    const double us = static_cast<double>(elapsedTicks) * (1000000.0 / 268111856.0);
    return g_timeBaseUs + static_cast<u64>(us + 0.5);
}

void ctrSystemPoll(CtrHidState *out)
{
    if (!out)
        return;
    std::memset(out, 0, sizeof(*out));
    hidScanInput();
    const u32 held = hidKeysHeld();
    const u32 down = hidKeysDown();
    out->keys = mapKeys(held);
    out->touchX = 0;
    out->touchY = 0;
    {
        touchPosition tp;
        hidTouchRead(&tp);
        // libctru's KEY_TOUCH is not a real HID key; a non-zero report is the
        // touch-down indication (the hardware reports 0,0 while released).
        out->touching = ((held & KEY_TOUCH) != 0) || tp.px != 0 || tp.py != 0;
        if (out->touching)
        {
            // 3DS bottom panel: 320x240 -> the DSi port's logical 256x192 space.
            int px = static_cast<int>(tp.px) * 256 / 320;
            int py = static_cast<int>(tp.py) * 192 / 240;
            if (px < 0) px = 0;
            if (px > 255) px = 255;
            if (py < 0) py = 0;
            if (py > 191) py = 191;
            out->touchX = px;
            out->touchY = py;
            out->keys |= (1u << 12);
        }
    }
    (void)down;
    // APT lifecycle: HOME-menu close / power requests end aptMainLoop().
    if (!aptMainLoop())
        out->exitRequested = true;
}

void ctrSystemWaitVBlank()
{
    gspWaitForVBlank();
    ++g_vblankCount;
}

static bool ensureFs()
{
    if (!g_fsReady)
    {
        const Result r = fsInit();
        g_fsReady = R_SUCCEEDED(r);
    }
    return g_fsReady;
}

bool ctrSystemMakeDirs(const char *path)
{
    if (!path || !*path)
        return false;
    ensureFs();
    char buf[512];
    std::snprintf(buf, sizeof(buf), "%s", path);
    // Strip a trailing slash.
    size_t len = std::strlen(buf);
    while (len > 1 && buf[len - 1] == '/')
        buf[--len] = '\0';
    // Create each component below "sdmc:/".
    char *p = buf;
    if (std::strncmp(buf, "sdmc:/", 6) == 0)
        p = buf + 5; // points at first '/'
    for (; *p; ++p)
    {
        if (*p == '/')
        {
            if (p == buf + 5) // the root "sdmc:/"
                continue;
            *p = '\0';
            if (buf[0])
                mkdir(buf, 0777);
            *p = '/';
        }
    }
    if (mkdir(buf, 0777) != 0)
    {
        struct stat st;
        if (stat(buf, &st) != 0 || !S_ISDIR(st.st_mode))
            return false;
    }
    return true;
}

void ctrSystemDebugPrint(const char *text)
{
    if (!text)
        return;
    // svcOutputDebugString is visible to emulators (Azahar's log) without
    // touching either LCD.
    svcOutputDebugString(text, std::strlen(text));
}

bool ctrSystemFileExists(const char *path)
{
    if (!path)
        return false;
    ensureFs();
    struct stat st;
    return stat(path, &st) == 0;
}

