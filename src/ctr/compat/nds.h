#pragma once

// libnds umbrella header for the native 3DS port. Only the API surface the
// Danielpro9 DS/DSi port actually uses is declared; implementations live in
// src/ctr/ctr_platform.cpp and src/ctr/ctr_gl_shim.cpp.

#include <nds/ndstypes.h>
#include <nds/arm9/math.h>
#include <nds/arm9/videoGL.h>
#include <nds/system_counter.h>

#ifdef __cplusplus
extern "C" {
#endif

// ---- common macros / helpers ----------------------------------------------

#ifndef RGB15
#define RGB15(r, g, b) ((u16)(((r) & 31) | (((g) & 31) << 5) | (((b) & 31) << 10)))
#define RGB5(r, g, b) RGB15(r, g, b)
#endif

#ifndef sassert
#define sassert(cond, msg) ((void)0)
#endif

#ifndef DC_FlushAll
static inline void DC_FlushAll(void) {}
static inline void DC_FlushRange(const void *addr, u32 size) { (void)addr; (void)size; }
static inline void DC_InvalidateRange(void *addr, u32 size) { (void)addr; (void)size; }
static inline void DC_InvalidateAll(void) {}
#endif

// ---- input -----------------------------------------------------------------

typedef enum KEYPAD_BITS
{
    KEY_A = BIT(0),
    KEY_B = BIT(1),
    KEY_SELECT = BIT(2),
    KEY_START = BIT(3),
    KEY_RIGHT = BIT(4),
    KEY_LEFT = BIT(5),
    KEY_UP = BIT(6),
    KEY_DOWN = BIT(7),
    KEY_R = BIT(8),
    KEY_L = BIT(9),
    KEY_X = BIT(10),
    KEY_Y = BIT(11),
    KEY_TOUCH = BIT(12),
    KEY_LID = BIT(13),
    KEY_DEBUG = BIT(14)
} KEYPAD_BITS;

typedef struct touchPosition
{
    u16 rawx, rawy;
    u16 px, py;
    u16 z1, z2;
} touchPosition;

void scanKeys(void);
u32 keysDown(void);
u32 keysHeld(void);
u32 keysUp(void);
void touchRead(touchPosition *touch);

// ---- system / timing -------------------------------------------------------

u16 ctrVCount(void);
extern volatile u16 g_ctrVCountBacking;
#define REG_VCOUNT (ctrVCount())

void swiWaitForVBlank(void);
void powerOn(u32 flags);
#define POWER_ALL 0xFFFF
void setCpuClock(bool fast);
bool isDSiMode(void);
void systemCounterSetup(void);

typedef void (*TimerCallback)(void);
void timerStart(int timer, int divider, u16 ticks, TimerCallback callback);
void timerStop(int timer);
#define TIMER_DATA(n) (g_ctrTimerData[(n)])
#define TIMER_FREQ_64(n) (0x10000 - (n))
#define ClockDivider_1 0
#define ClockDivider_64 2
extern volatile u16 g_ctrTimerData[4];

#define IRQ_VBLANK 0
#define IRQ_TIMER 3
typedef void (*IrqHandler)(void);
void irqInit(void);
void irqSet(int irq, IrqHandler handler);
void irqEnable(int irq);
void irqDisable(int irq);

#define FIFO_DSWIFI 0
#define FIFO_USER_01 1
#define FIFO_USER_02 2
#define FIFO_USER_03 3
#define FIFO_MAX_DATA_BYTES 128
typedef void (*FifoDatamsgHandlerFunc)(int numBytes, void *userdata);
typedef void (*FifoValue32HandlerFunc)(u32 value32, void *userdata);
void fifoInit(void);
void fifoSetValue32Handler(u32 channel, FifoValue32HandlerFunc handler, void *userdata);
void fifoSendValue32(u32 channel, u32 value32);
bool fifoSendDatamsg(u32 channel, u32 num_bytes, const void *data);
void fifoGetDatamsg(u32 channel, int num_bytes, u8 *dst);
void fifoSetDatamsgHandler(u32 channel, FifoDatamsgHandlerFunc handler, void *userdata);

// ---- memory ----------------------------------------------------------------

u8 *getHeapStart(void);
u8 *getHeapEnd(void);
u8 *getHeapLimit(void);
void reduceHeapSize(u32 bytes);
static inline int enterCriticalSection(void) { return 0; }
static inline void leaveCriticalSection(int) {}

// ---- video / 2D engine -----------------------------------------------------

#define DISPLAY_VIDEO_MODE(n) (n)
#define ENABLE_3D (1 << 3)
#define DISPLAY_BG0_ACTIVE (1 << 8)
#define DISPLAY_BG1_ACTIVE (1 << 9)
#define DISPLAY_BG2_ACTIVE (1 << 10)
#define DISPLAY_BG3_ACTIVE (1 << 11)
#define DISPLAY_SPR_ACTIVE (1 << 12)
#define DISPLAY_MODE_NORMAL (1 << 16)
#define MODE_0_2D (DISPLAY_VIDEO_MODE(0) | DISPLAY_MODE_NORMAL)
#define MODE_5_2D (DISPLAY_VIDEO_MODE(5) | DISPLAY_MODE_NORMAL)
#define MODE_0_3D (MODE_0_2D | DISPLAY_BG0_ACTIVE | ENABLE_3D)

#define MAP_BASE_SHIFT 8
#define TILE_BASE_SHIFT 2
#define BG_TILE_BASE(base) ((base) << TILE_BASE_SHIFT)
#define BG_MAP_BASE(base) ((base) << MAP_BASE_SHIFT)
#define BG_BMP_BASE(base) ((base) << MAP_BASE_SHIFT)
#define BG_PRIORITY(n) (n)
#define BG_32x32 0
#define BG_COLOR_16 0
#define BG_BMP8_256x256 ((1 << 14) | BIT(7))

typedef enum
{
    BgType_Text8bpp = 0,
    BgType_Text4bpp,
    BgType_Rotation,
    BgType_ExRotation,
    BgType_Bmp8,
    BgType_Bmp16
} BgType;

typedef enum
{
    BgSize_T_256x256 = (0 << 14) | (1 << 16),
    BgSize_T_512x256 = (1 << 14) | (1 << 16),
    BgSize_T_256x512 = (2 << 14) | (1 << 16),
    BgSize_T_512x512 = (3 << 14) | (1 << 16)
} BgSize;

// VRAM bank mode constants (values only need to be distinct; the 3DS shim
// keeps the 2D background in plain system memory).
enum
{
    VRAM_A_TEXTURE = 1,
    VRAM_B_TEXTURE = 2,
    VRAM_C_TEXTURE = 3,
    VRAM_D_TEXTURE = 4,
    VRAM_E_TEX_PALETTE = 5,
    VRAM_H_SUB_BG = 6,
    VRAM_I_SUB_BG_0x06208000 = 7,
    VRAM_H_LCD = 8,
    VRAM_C_SUB_BG = 9,
    VRAM_A_MAIN_BG = 10,
    VRAM_ENABLE = 0x80
};

extern u32 g_ctrRegDispcnt;
extern u32 g_ctrRegDispcntSub;
extern u16 g_ctrRegBg0Cnt;
extern u16 g_ctrRegBg1Cnt;
extern u16 g_ctrRegBg2CntSub;
extern u16 g_ctrRegBg2PaSub;
extern u16 g_ctrRegBg2PbSub;
extern u16 g_ctrRegBg2PcSub;
extern u16 g_ctrRegBg2PdSub;
extern s32 g_ctrRegBg2XSub;
extern s32 g_ctrRegBg2YSub;
extern u16 g_ctrRegBldCnt;
extern u16 g_ctrRegBldY;
extern u16 g_ctrBgPalette[256];
extern u16 g_ctrBgPaletteSub[256];
extern u32 g_ctrVramCr, g_ctrVramACr, g_ctrVramBCr, g_ctrVramCCr, g_ctrVramDCr;
extern u32 g_ctrVramECr, g_ctrVramFCr, g_ctrVramGCr, g_ctrVramHCr, g_ctrVramICr;

#define REG_DISPCNT g_ctrRegDispcnt
#define REG_DISPCNT_SUB g_ctrRegDispcntSub
#define REG_BG0CNT g_ctrRegBg0Cnt
#define REG_BG1CNT g_ctrRegBg1Cnt
#define REG_BG2CNT_SUB g_ctrRegBg2CntSub
#define REG_BG2PA_SUB g_ctrRegBg2PaSub
#define REG_BG2PB_SUB g_ctrRegBg2PbSub
#define REG_BG2PC_SUB g_ctrRegBg2PcSub
#define REG_BG2PD_SUB g_ctrRegBg2PdSub
#define REG_BG2X_SUB g_ctrRegBg2XSub
#define REG_BG2Y_SUB g_ctrRegBg2YSub
#define REG_BLDCNT g_ctrRegBldCnt
#define REG_BLDY g_ctrRegBldY
#define BG_PALETTE g_ctrBgPalette
#define BG_PALETTE_SUB g_ctrBgPaletteSub
#define VRAM_CR g_ctrVramCr
#define VRAM_A_CR g_ctrVramACr
#define VRAM_B_CR g_ctrVramBCr
#define VRAM_C_CR g_ctrVramCCr
#define VRAM_D_CR g_ctrVramDCr
#define VRAM_E_CR g_ctrVramECr
#define VRAM_F_CR g_ctrVramFCr
#define VRAM_G_CR g_ctrVramGCr
#define VRAM_H_CR g_ctrVramHCr
#define VRAM_I_CR g_ctrVramICr

#define BLEND_FADE_WHITE (1 << 14)
#define BLEND_SRC_BG0 (1 << 0)

void videoSetMode(u32 mode);
void videoSetModeSub(u32 mode);
void vramSetBankA(u32 mode);
void vramSetBankB(u32 mode);
void vramSetBankC(u32 mode);
void vramSetBankD(u32 mode);
void vramSetBankE(u32 mode);
void vramSetBankF(u32 mode);
void vramSetBankG(u32 mode);
void vramSetBankH(u32 mode);
void vramSetBankI(u32 mode);
void vramRestorePrimaryBanks(u32 saved);

int bgInitSub(int layer, int type, int size, int mapBase, int tileBase);
int bgInit(int layer, int type, int size, int mapBase, int tileBase);
void *bgGetGfxPtr(int id);
u16 *bgGetMapPtr(int id);
void bgSetPriority(int id, unsigned int priority);

// Bottom-screen software framebuffer (fake 48 KB sub BG VRAM banks H+I).
u8 *ctrSubBgVram(void);
const u8 *ctrSubBgVramConst(void);
u32 ctrSubVideoMode(void);

// ---- sound (DS API shim; playback implemented in ctr_platform.cpp) ---------
typedef enum
{
    SoundFormat_8Bit = 0,
    SoundFormat_16Bit = 1,
    SoundFormat_ADPCM = 2,
    SoundFormat_PSG = 3
} SoundFormat;

void soundEnable(void);
void soundDisable(void);
int soundPlaySampleChannel(int channel, const void *data, SoundFormat format,
                           u32 dataSize, u16 freq, u8 volume, u8 pan,
                           bool loop, u16 loopPoint);
static inline int soundPlaySample(const void *data, SoundFormat format,
                                  u32 dataSize, u16 freq, u8 volume, u8 pan,
                                  bool loop, u16 loopPoint)
{
    return soundPlaySampleChannel(-1, data, format, dataSize, freq, volume, pan, loop, loopPoint);
}
void soundKill(int channel);
void soundSetVolume(int channel, u8 volume);

// ---- DMA (no-ops on 3DS; DSi fast paths are disabled) ----------------------
#define DMA_FIFO 0
static inline bool dmaBusy(int channel) { (void)channel; return false; }
static inline void dmaSetParams(int channel, const void *src, void *dst, u32 flags)
{ (void)channel; (void)src; (void)dst; (void)flags; }

// libnds FIFO command constants (only used by compiled-away DS GX emitters)
#define FIFO_NOP 0x0
#define FIFO_VERTEX16 0x1
#define FIFO_COLOR 0x2
#define FIFO_TEX_COORD 0x3
#define FIFO_NORMAL 0x4
#define FIFO_TEX_FORMAT 0x5
#define FIFO_BEGIN 0x6
#define FIFO_VERTEX_XY 0x25
#define FIFO_VERTEX_XZ 0x26
#define FIFO_VERTEX_YZ 0x27
#define FIFO_COMMAND_PACK(a, b, c, d) ((u32)(a) | ((u32)(b) << 8) | ((u32)(c) << 16) | ((u32)(d) << 24))

// ---- misc stubs ------------------------------------------------------------

// libnds crash/exception hooks are replaced by a simple 3DS handler.
void libndsCrash(const char *message);

#ifdef __cplusplus
}
#endif
