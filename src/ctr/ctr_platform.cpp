// ctr_platform.cpp -- libnds compatibility glue + DSi bootstrap/storage/UI
// presentation for the native 3DS build.
//
// The Danielpro9 DSi port is kept as the game engine; this file answers the
// libnds entry points it calls (input, timing, 2D bottom-screen VRAM,
// storage, bootstrap, top-text stubs, ARM7 stubs) on top of the libctru
// bridge in ctr_system3ds.cpp.

#include "ctr/ctr_bridge.h"
#include "nds.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <malloc.h>

#include "dsi/DsiEarlyInit.h"
#include "dsi/system/DsiBootstrap.h"
#include "dsi/system/DsiArm7Compress.h"
#include "dsi/system/DsiCrashHandler.h"
#include "dsi/minecraft/DsiTopText.h"
#include "platform/Log.h"
#include "lwjgl/Display.h"
#include "java/String.h"
#include "client/Minecraft.h"

// ---- register / hardware shadows -------------------------------------------

u32 g_ctrGfxControl = 0;
u32 g_ctrGfxStatus = 0;
u32 g_ctrGfxColor = 0x7FFFu;
u32 g_ctrGfxNormal = 0;
u32 g_ctrGfxPolyFormat = 0xFFF7FFFFu;
u32 g_ctrGfxAlphaTest = 3;
u16 g_ctrGfxClearDepth = 0x7FFF;
u32 g_ctrGfxClearColor = 0;
u32 g_ctrGfxPolygonRamUsage = 0;
u32 g_ctrGfxVertexRamUsage = 0;
u16 g_ctrGfxViewport[4] = {0, 0, 255, 191};
u32 g_ctrGfxTexCoord = 0;
u32 g_ctrGfxTexFormat = 0;
u32 g_ctrGfxFifo = 0;
u16 g_ctrGfxFogTable[32] = {};

u32 g_ctrRegDispcnt = 0;
u32 g_ctrRegDispcntSub = 0;
u16 g_ctrRegBg0Cnt = 0;
u16 g_ctrRegBg1Cnt = 0;
u16 g_ctrRegBg2CntSub = 0;
u16 g_ctrRegBg2PaSub = 0;
u16 g_ctrRegBg2PbSub = 0;
u16 g_ctrRegBg2PcSub = 0;
u16 g_ctrRegBg2PdSub = 0;
s32 g_ctrRegBg2XSub = 0;
s32 g_ctrRegBg2YSub = 0;
u16 g_ctrRegBldCnt = 0;
u16 g_ctrRegBldY = 0;
u16 g_ctrBgPalette[256] = {};
u16 g_ctrBgPaletteSub[256] = {};
u32 g_ctrVramCr = 0, g_ctrVramACr = 0, g_ctrVramBCr = 0, g_ctrVramCCr = 0, g_ctrVramDCr = 0;
u32 g_ctrVramECr = 0, g_ctrVramFCr = 0, g_ctrVramGCr = 0, g_ctrVramHCr = 0, g_ctrVramICr = 0;
volatile u16 g_ctrVCountBacking = 0;
volatile u16 g_ctrTimerData[4] = {};

// ---- internal state --------------------------------------------------------

namespace
{
u32 g_keysHeld = 0;
u32 g_keysDown = 0;
u32 g_keysUp = 0;
u32 g_keysPrev = 0;
int g_touchPx = 0, g_touchPy = 0;
bool g_exitRequested = false;

u8 g_subVram[48 * 1024] = {};
u32 g_subVideoMode = MODE_0_2D;
int g_bgMapBase[4] = {0, 0, 0, 0};
int g_bgTileBase[4] = {0, 0, 0, 0};
u64 g_lastVBlankStartUs = 0;

bool g_storageTried = false;
bool g_storageReady = false;
char g_saveDir[128] = "sdmc:/OptiCraftDSi";

const u32 kLibndsTouchBit = 1u << 12;

bool fileExistsCtr(const char *path)
{
    return ctrSystemFileExists(path);
}

void updateVBlankClock()
{
    const u64 now = ctrSystemMicros();
    // DS line timing: 263 lines, 63.56 us/line, vblank starts at line 192.
    const u64 elapsed = now - g_lastVBlankStartUs;
    g_ctrVCountBacking = static_cast<u16>((192ull + elapsed / 64ull) % 263ull);
}
}

// ---- input -----------------------------------------------------------------

void scanKeys(void)
{
    CtrHidState h;
    ctrSystemPoll(&h);
    g_exitRequested = g_exitRequested || h.exitRequested;
    g_keysPrev = g_keysHeld;
    g_keysHeld = h.keys;
    g_keysDown = g_keysHeld & ~g_keysPrev;
    g_keysUp = g_keysPrev & ~g_keysHeld;
    g_touchPx = h.touchX;
    g_touchPy = h.touchY;
}

u32 keysDown(void) { return g_keysDown; }
u32 keysHeld(void) { return g_keysHeld; }
u32 keysUp(void) { return g_keysUp; }

void touchRead(touchPosition *touch)
{
    if (!touch)
        return;
    std::memset(touch, 0, sizeof(*touch));
    touch->px = static_cast<u16>(g_touchPx);
    touch->py = static_cast<u16>(g_touchPy);
    touch->rawx = touch->px;
    touch->rawy = touch->py;
}

// Extra helper for Display_dsi.cpp: let HOME/power close the app cleanly.
extern "C" bool ctrShouldExit(void) { return g_exitRequested; }

// ---- timing ----------------------------------------------------------------

void systemCounterSetup(void) {}
u64 systemCounterGetTicks(void)
{
    // 523655 ticks per second (BUS_CLOCK / 64), matching every timing formula
    // in the DSi port (PlatformCompat.h, Log.cpp, DsiFramePhases.cpp).
    return (ctrSystemMicros() * 523655ull) / 1000000ull;
}
u32 systemCounterTicksToMsec(u32 ticks) { return static_cast<u32>((static_cast<u64>(ticks) * 1000ull) / 523655ull); }
u32 systemCounterTicksToUsec(u32 ticks) { return static_cast<u32>((static_cast<u64>(ticks) * 1000000ull) / 523655ull); }
u32 systemCounterCountDown(u32, bool) { return 0; }

u16 ctrVCount(void)
{
    updateVBlankClock();
    return g_ctrVCountBacking;
}

void swiWaitForVBlank(void)
{
    ctrSystemWaitVBlank();
    g_lastVBlankStartUs = ctrSystemMicros();
    g_ctrVCountBacking = 192;
}

// ---- system / misc ---------------------------------------------------------

void powerOn(u32) {}
void setCpuClock(bool) {}
bool isDSiMode(void) { return true; }
void timerStart(int, int, u16, TimerCallback) {}
void timerStop(int) {}
void irqInit(void) {}
void irqSet(int, IrqHandler) {}
void irqEnable(int) {}
void irqDisable(int) {}
void fifoInit(void) {}
void fifoSetValue32Handler(u32, FifoValue32HandlerFunc, void *) {}
void fifoSendValue32(u32, u32) {}
bool fifoSendDatamsg(u32, u32, const void *) { return false; }
void fifoGetDatamsg(u32, int, u8 *) {}
void fifoSetDatamsgHandler(u32, FifoDatamsgHandlerFunc, void *) {}

static char g_fakeHeap[1024];
u8 *getHeapStart(void) { return reinterpret_cast<u8 *>(&g_fakeHeap[0]); }
u8 *getHeapEnd(void) { return reinterpret_cast<u8 *>(&g_fakeHeap[0]) + (mallinfo().uordblks & 0); }
u8 *getHeapLimit(void) { return reinterpret_cast<u8 *>(&g_fakeHeap[0]) + 15u * 1024u * 1024u; }
void reduceHeapSize(u32) {}

// ---- video / 2D engine -----------------------------------------------------

void videoSetMode(u32 mode) { g_ctrRegDispcnt = mode; }
void videoSetModeSub(u32 mode) { g_subVideoMode = mode; }
void vramSetBankA(u32) {}
void vramSetBankB(u32) {}
void vramSetBankC(u32) {}
void vramSetBankD(u32) {}
void vramSetBankE(u32) {}
void vramSetBankF(u32) {}
void vramSetBankG(u32) {}
void vramSetBankH(u32) {}
void vramSetBankI(u32) {}
void vramRestorePrimaryBanks(u32) {}

int bgInitSub(int layer, int type, int size, int mapBase, int tileBase)
{
    (void)type;
    (void)size;
    if (layer < 0 || layer >= 4)
        return -1;
    g_bgMapBase[layer] = mapBase;
    g_bgTileBase[layer] = tileBase;
    return layer;
}
int bgInit(int layer, int type, int size, int mapBase, int tileBase)
{
    return bgInitSub(layer, type, size, mapBase, tileBase);
}
void *bgGetGfxPtr(int id)
{
    (void)id;
    return g_subVram;
}
u16 *bgGetMapPtr(int id)
{
    const int base = (id >= 0 && id < 4) ? g_bgMapBase[id] : 23;
    return reinterpret_cast<u16 *>(g_subVram + base * 2048);
}
void bgSetPriority(int, unsigned int) {}

u8 *ctrSubBgVram(void) { return g_subVram; }
const u8 *ctrSubBgVramConst(void) { return g_subVram; }
u32 ctrSubVideoMode(void) { return g_subVideoMode; }

// ---- console stubs (not used by kept DSi sources; main uses libctru's) -----

// ---- sound stubs -----------------------------------------------------------

// Basic stub layer: the game runs silently until the 3DS audio mixer below
// (phase 2 of the plan) is enabled. The sound code paths stay exercised.
void soundEnable(void) {}
void soundDisable(void) {}
int soundPlaySampleChannel(int, const void *, SoundFormat, u32, u16, u8, u8, bool, u16)
{
    return -1;
}
void soundKill(int) {}
void soundSetVolume(int, u8) {}

// ---- heap reporting --------------------------------------------------------

u32 dsiGetHeapCeiling(void) { return 60u * 1024u * 1024u; }
u32 dsiGetHeapCommitted(void)
{
    const struct mallinfo mi = mallinfo();
    return static_cast<u32>(mi.arena);
}
u32 dsiGetHeapInUse(void)
{
    const struct mallinfo mi = mallinfo();
    return static_cast<u32>(mi.uordblks);
}
u32 dsiGetHeapFreeInside(void)
{
    const struct mallinfo mi = mallinfo();
    return static_cast<u32>(mi.fordblks);
}
u32 dsiGetHeapFreeBlocks(void)
{
    const struct mallinfo mi = mallinfo();
    return static_cast<u32>(mi.ordblks);
}
u32 dsiLargestFreeBlock(void) { return 8u * 1024u * 1024u; }
void dsiHeapProfileReport(void) {}
void dsiReclaimBootCode(void) {}

// ---- storage / bootstrap ---------------------------------------------------

namespace
{
void chooseSaveDir()
{
    static const char *const kDirs[2] = {"sdmc:/OptiCraftDSi", "sdmc:/OptiCraft"};
    for (const char *dir : kDirs)
    {
        char path[256];
        std::snprintf(path, sizeof(path), "%s/assets.pak", dir);
        if (fileExistsCtr(path))
        {
            std::snprintf(g_saveDir, sizeof(g_saveDir), "%s", dir);
            return;
        }
        std::snprintf(path, sizeof(path), "%s/data/assets/terrain.png", dir);
        if (fileExistsCtr(path))
        {
            std::snprintf(g_saveDir, sizeof(g_saveDir), "%s", dir);
            return;
        }
    }
    std::snprintf(g_saveDir, sizeof(g_saveDir), "%s", kDirs[0]);
}
}

bool dsiEnsureStorage(void)
{
    if (g_storageTried)
        return g_storageReady;
    g_storageTried = true;
    MC_LOG_INFO("dsi", "mounting sdmc: storage...\n");
    chooseSaveDir();
    if (!ctrSystemMakeDirs(g_saveDir))
    {
        MC_LOG_WARN("dsi", "could not create %s\n", g_saveDir);
        // Still try: sdmc root itself may work with existing directory.
    }
    if (!McLog::openSessionFile(g_saveDir))
        MC_LOG_WARN("dsi", "could not create debug.log in %s\n", g_saveDir);
    g_storageReady = true;
    MC_LOG_INFO("dsi", "storage ready, save dir %s\n", g_saveDir);
    return g_storageReady;
}

bool dsiNitroMounted(void) { return false; }

const char *dsiGetSaveDir(void)
{
    dsiEnsureStorage();
    return g_saveDir;
}

void dsiEnsureEarlyVideo(void)
{
    systemCounterSetup();
    ctrGlInitState(); // initializes citro3d/PICA renderer and GL default state
    MC_LOG_INFO("dsi", "OptiCraft DSi-port native 3DS\n");
    MC_LOG_INFO("dsi", "video ok: top=400x240 bottom=320x240 (DSi mode 256x192 logical, adapted)\n");
}

void dsiInstallCrashHandler() {}
const char *volatile g_dsiActivity = "startup";

namespace dsierr
{
void showScreen(const char *, const char *, unsigned long, unsigned long, bool) {}
}

// ARM7 chunk compression: not present on 3DS, caller falls back to ARM9 zlib.
bool dsiArm7BeginCompress(const void *, std::size_t) { return false; }
DsiArm7CompressResult dsiArm7PollCompress(std::size_t &len) { len = 0; return DsiArm7CompressResult::Failed; }
const void *dsiArm7CompressedData() { return nullptr; }
void dsiArm7ReleaseCompressBuffers() {}
uint64_t dsiArm7CompressElapsedUs() { return 0; }

// Top-screen 2D text layer: disabled; FontRenderer falls back to 3D quads.
bool dsiTopTextAvailable() { return false; }
void dsiTopTextBegin(int) {}
void dsiTopTextEnd() {}
void dsiTopTextKeep() {}
void dsiTopTextAfterFrame() {}
DsiGlyphSink *dsiTopTextSink() { return nullptr; }
const unsigned char *dsiFontGlyphMask(int, int) { return nullptr; }
void dsiFontGlyphMasksDone() {}

// ---- DsiBootstrap ----------------------------------------------------------

namespace DsiBootstrap
{
bool initialize()
{
    MC_LOG_INFO("dsi", "main() entered (native 3DS)\n");
    const bool storageOk = dsiEnsureStorage();
    if (!storageOk)
    {
        MC_LOG_ERROR("dsi", "*** storage unavailable -- cannot continue ***\n");
        return false;
    }
    char path[256];
    std::snprintf(path, sizeof(path), "%s/assets.pak", dsiGetSaveDir());
    std::snprintf(path, sizeof(path), "%s/data/assets/terrain.png", dsiGetSaveDir());
    const bool hasPak = fileExistsCtr((std::string(dsiGetSaveDir()) + "/assets.pak").c_str());
    const bool hasLoose = fileExistsCtr((std::string(dsiGetSaveDir()) + "/data/assets/terrain.png").c_str()) ||
                          fileExistsCtr((std::string(dsiGetSaveDir()) + "/data/assets/assets/terrain.png").c_str());
    if (!hasPak && !hasLoose)
    {
        MC_LOG_ERROR("dsi", "game data missing: no %s/assets.pak and no %s/data\n", dsiGetSaveDir(), dsiGetSaveDir());
        ctrSystemDebugPrint("OptiCraft: game data missing (sdmc:/OptiCraftDSi/assets.pak)\n");
        return false;
    }
    MC_LOG_INFO("dsi", "game data present: assets.pak=%d loose=%d\n", hasPak ? 1 : 0, hasLoose ? 1 : 0);
    dsiInstallCrashHandler();
    MC_LOG_INFO("dsi", "starting display/render...\n");
    lwjgl::Display::create();
    return true;
}

void shutdown()
{
}
}

// ---- bottom-screen 2D rasteriser -> 320x240 RGBA8 --------------------------

namespace
{
inline void putExpanded(u8 *dst, u16 c15)
{
    const unsigned r = c15 & 31u, g = (c15 >> 5) & 31u, b = (c15 >> 10) & 31u;
    dst[0] = static_cast<u8>((r << 3) | (r >> 2));
    dst[1] = static_cast<u8>((g << 3) | (g >> 2));
    dst[2] = static_cast<u8>((b << 3) | (b >> 2));
    dst[3] = 255;
}

void renderBottomBitmap(u8 *rgba, const u8 *indexed, const u16 *palette)
{
    // 256x192 -> 320x240 (exact 4:3, 5/4 uniform scale, nearest).
    static int mapX[320], mapY[240];
    static bool mapsReady = false;
    if (!mapsReady)
    {
        for (int x = 0; x < 320; ++x) mapX[x] = x * 4 / 5;
        for (int y = 0; y < 240; ++y) mapY[y] = y * 4 / 5;
        mapsReady = true;
    }
    for (int y = 0; y < 240; ++y)
    {
        const u8 *srcRow = indexed + mapY[y] * 256;
        u8 *dstRow = rgba + y * 320 * 4;
        for (int x = 0; x < 320; ++x)
            putExpanded(dstRow + x * 4, palette[srcRow[mapX[x]]]);
    }
}

void renderBottomTileBg(u8 *rgba)
{
    static u8 indexed[256 * 192];
    const u8 *vram = g_subVram;
    const u16 *map = reinterpret_cast<const u16 *>(vram + 23 * 2048);
    for (int ty = 0; ty < 24; ++ty)
    {
        for (int tx = 0; tx < 32; ++tx)
        {
            const u16 entry = map[ty * 32 + tx];
            const int tile = entry & 0x3FF;
            const bool flipH = (entry & (1u << 10)) != 0;
            const bool flipV = (entry & (1u << 11)) != 0;
            const u8 *tileData = vram + tile * 64;
            for (int py = 0; py < 8; ++py)
            {
                const int sy = flipV ? 7 - py : py;
                u8 *dst = indexed + (ty * 8 + py) * 256 + tx * 8;
                const u8 *src = tileData + sy * 8;
                for (int px = 0; px < 8; ++px)
                    dst[px] = src[flipH ? 7 - px : px];
            }
        }
    }
    renderBottomBitmap(rgba, indexed, g_ctrBgPaletteSub);
}
}

bool ctrPlatformRenderBottom(std::uint8_t *rgba320x240)
{
    if (!rgba320x240)
        return false;
    const bool canvasMode = ((g_subVideoMode & 7u) == 5u) && ((g_subVideoMode & DISPLAY_BG2_ACTIVE) != 0);
    if (canvasMode)
    {
        // DsiBottomCanvas writes a linear 256x192 8bpp bitmap into what was
        // sub VRAM bank H+I (48 KB); see bitmapVram()'s 3DS branch.
        renderBottomBitmap(rgba320x240, g_subVram, g_ctrBgPaletteSub);
        return true;
    }
    if ((g_ctrRegDispcntSub & DISPLAY_BG0_ACTIVE) != 0)
    {
        renderBottomTileBg(rgba320x240);
        return true;
    }
    std::memset(rgba320x240, 0, 320 * 240 * 4);
    return false;
}

