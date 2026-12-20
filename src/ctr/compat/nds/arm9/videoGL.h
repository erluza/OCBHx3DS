#pragma once

// libnds videoGL API surface used by the DSi port, reimplemented on the 3DS
// PICA200 in src/ctr/ctr_gl_shim.cpp. Constants keep libnds' numeric values
// so the DSi code's own bit tests (POLY_*, GL_TEXTURE_*, etc.) are unchanged.

#include <nds/ndstypes.h>
#include <nds/arm9/math.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MAX_TEXTURES 2048
#define GL_MAX_DEPTH 0x7FFF

typedef enum
{
    GL_TRIANGLES = 0,
    GL_QUADS = 1,
    GL_TRIANGLE_STRIP = 2,
    GL_QUAD_STRIP = 3,
    GL_TRIANGLE = 0,
    GL_QUAD = 1
} GL_GLBEGIN_ENUM;

typedef enum
{
    GL_PROJECTION = 0,
    GL_POSITION = 1,
    GL_MODELVIEW = 2,
    GL_TEXTURE = 3
} GL_MATRIX_MODE_ENUM;

typedef enum
{
    GL_AMBIENT = 0x01,
    GL_DIFFUSE = 0x02,
    GL_AMBIENT_AND_DIFFUSE = 0x03,
    GL_SPECULAR = 0x04,
    GL_SHININESS = 0x08,
    GL_EMISSION = 0x10
} GL_MATERIALS_ENUM;

enum GL_POLY_FORMAT_ENUM
{
    POLY_FORMAT_LIGHT0 = (1 << 0),
    POLY_FORMAT_LIGHT1 = (1 << 1),
    POLY_FORMAT_LIGHT2 = (1 << 2),
    POLY_FORMAT_LIGHT3 = (1 << 3),
    POLY_MODULATION = (0 << 4),
    POLY_DECAL = (1 << 4),
    POLY_TOON_HIGHLIGHT = (2 << 4),
    POLY_SHADOW = (3 << 4),
    POLY_CULL_FRONT = (1 << 6),
    POLY_CULL_BACK = (2 << 6),
    POLY_CULL_NONE = (3 << 6),
    POLY_TRANS_KEEP_DEPTH = (0 << 11),
    POLY_TRANS_SET_DEPTH = (1 << 11),
    POLY_HIDE_FAR_POLYS = (0 << 12),
    POLY_RENDER_FAR_POLYS = (1 << 12),
    POLY_HIDE_1DOT_POLYS = (0 << 13),
    POLY_RENDER_1DOT_POLYS = (1 << 13),
    POLY_DEPTH_TEST_LESS = (0 << 14),
    POLY_DEPTH_TEST_EQUAL = (1 << 14),
    POLY_FOG = (1 << 15)
};

#define POLY_ALPHA(n) ((u32)(n) << 16)
#define POLY_ID(n) ((u32)(n) << 24)

typedef enum
{
    GL_TEXTURE_WRAP_S = (1 << 16),
    GL_TEXTURE_WRAP_T = (1 << 17),
    GL_TEXTURE_FLIP_S = (1 << 18),
    GL_TEXTURE_FLIP_T = (1 << 19),
    GL_TEXTURE_COLOR0_TRANSPARENT = (1 << 29),
    TEXGEN_OFF = (0 << 30),
    TEXGEN_TEXCOORD = (1 << 30),
    TEXGEN_NORMAL = (int)(2U << 30),
    TEXGEN_POSITION = (int)(3U << 30)
} GL_TEXTURE_PARAM_ENUM;

// RenderAPI_DSI only spells the two bits it sets; keep a generic alias for
// source compatibility with libnds' documentation names.
#ifndef GL_TEXTURE_WRAP
#define GL_TEXTURE_WRAP (GL_TEXTURE_WRAP_S | GL_TEXTURE_WRAP_T)
#endif

typedef enum
{
    GL_NOTEXTURE = 0,
    GL_RGB32_A3 = 1,
    GL_RGB4 = 2,
    GL_RGB16 = 3,
    GL_RGB256 = 4,
    GL_COMPRESSED = 5,
    GL_RGB8_A5 = 6,
    GL_RGBA = 7,
    GL_RGB = 8
} GL_TEXTURE_TYPE_ENUM;

typedef enum
{
    GL_TEXTURE_2D = (1 << 0),
    GL_TOON_HIGHLIGHT = (1 << 1),
    GL_ALPHA_TEST = (1 << 2),
    GL_BLEND = (1 << 3),
    GL_ANTIALIAS = (1 << 4),
    GL_OUTLINE = (1 << 5),
    GL_FOG_ONLY_ALPHA = (1 << 6),
    GL_FOG = (1 << 7),
    GL_COLOR_UNDERFLOW = (1 << 12),
    GL_POLY_OVERFLOW = (1 << 13),
    GL_CLEAR_BMP = (1 << 14)
} DISP3DCNT_ENUM;

typedef enum
{
    GL_GET_VERTEX_RAM_COUNT = 0,
    GL_GET_POLYGON_RAM_COUNT,
    GL_GET_MATRIX_VECTOR,
    GL_GET_MATRIX_POSITION,
    GL_GET_MATRIX_PROJECTION,
    GL_GET_MATRIX_CLIP,
    GL_GET_TEXTURE_WIDTH,
    GL_GET_TEXTURE_HEIGHT,
    GL_GET_VIEWPORT
} GL_GET_ENUM;

// Hardware register shadows. The real DS code pokes these directly; on 3DS
// they are plain variables owned by src/ctr/ctr_platform.cpp (and the GL shim
// reads/writes the few that carry live state).
extern u32 g_ctrGfxControl;
extern u32 g_ctrGfxStatus;
extern u32 g_ctrGfxColor;
extern u32 g_ctrGfxNormal;
extern u32 g_ctrGfxPolyFormat;
extern u32 g_ctrGfxAlphaTest;
extern u16 g_ctrGfxClearDepth;
extern u32 g_ctrGfxClearColor;
extern u32 g_ctrGfxPolygonRamUsage;
extern u32 g_ctrGfxVertexRamUsage;
extern u16 g_ctrGfxViewport[4];
extern u32 g_ctrGfxTexCoord;
extern u32 g_ctrGfxTexFormat;
extern u32 g_ctrGfxFifo;
extern u16 g_ctrGfxFogTable[32];

#define GFX_CONTROL g_ctrGfxControl
#define GFX_STATUS g_ctrGfxStatus
#define GFX_COLOR g_ctrGfxColor
#define GFX_NORMAL g_ctrGfxNormal
#define GFX_POLY_FORMAT g_ctrGfxPolyFormat
#define GFX_ALPHA_TEST g_ctrGfxAlphaTest
#define GFX_CLEAR_DEPTH g_ctrGfxClearDepth
#define GFX_CLEAR_COLOR g_ctrGfxClearColor
#define GFX_POLYGON_RAM_USAGE g_ctrGfxPolygonRamUsage
#define GFX_VERTEX_RAM_USAGE g_ctrGfxVertexRamUsage
#define GFX_TEX_COORD g_ctrGfxTexCoord
#define GFX_TEX_FORMAT g_ctrGfxTexFormat
#define GFX_FIFO g_ctrGfxFifo
#define GFX_FOG_TABLE g_ctrGfxFogTable
#define GFX_STATUS_MATRIX_STACK_ERROR (1u << 15)
#define GFX_STATUS_MATRIX_STACK_BUSY (1u << 16)
#define GFX_TRANS_SET_DEPTH (1u << 11)

// ---- GL entry points (implemented by src/ctr/ctr_gl_shim.cpp) -------------

int glInit(void);
void glResetTextures(void);
void glResetMatrixStack(void);
void glFlush(u8 mode);
int glBindTexture(int target, int name);
int glGenTextures(int n, int *names);
int glDeleteTextures(int n, int *names);
int glTexImage2D(int target, int empty1, GL_TEXTURE_TYPE_ENUM type, int sizeX, int sizeY,
                 int empty2, int param, const void *texture);
int glTexImageNtr2D(GL_TEXTURE_TYPE_ENUM type, int sizeX, int sizeY, int param,
                    const void *texture, const void *textureExt);
int glColorTableNtr(size_t num_colors, const void *table);
int glTexParameter(int target, int param);
u32 glGetTexParameter(void);
void *glGetTexturePointer(int name);
void glTexCoord2f(float s, float t);
void glTexCoord2t16(t16 u, t16 v);
void glTexCoord2i(t16 u, t16 v);
void glTexCoord2f32(int32_t u, int32_t v);
void glVertex3f(float x, float y, float z);
void glVertex3v16(v16 x, v16 y, v16 z);
void glVertex2v16(v16 x, v16 y);
void glColor3b(uint8_t red, uint8_t green, uint8_t blue);
void glColor3f(float red, float green, float blue);
void glColor4f(float red, float green, float blue, float alpha);
void glColor(rgb color);
void glNormal3f(float x, float y, float z);
void glNormal(u32 normal);
void glBegin(GL_GLBEGIN_ENUM mode);
void glEnd(void);
void glPolyFmt(u32 params);
void glMatrixMode(GL_MATRIX_MODE_ENUM mode);
void glLoadIdentity(void);
void glLoadMatrix4x4(const m4x4 *m);
void glPushMatrix(void);
void glPopMatrix(int num);
void glTranslatef32(int x, int y, int z);
void glTranslate3f32(int x, int y, int z);
void glTranslatef(float x, float y, float z);
void glScalef32(int x, int y, int z);
void glScalef(float x, float y, float z);
void glRotateXi(int angle);
void glRotateYi(int angle);
void glRotateZi(int angle);
void glRotatef32i(int angle, int x, int y, int z);
void glRotatef(float angle, float x, float y, float z);
void glFrustumf32(int left, int right, int bottom, int top, int near, int far);
void glOrthof32(int left, int right, int bottom, int top, int zNear, int zFar);
void glViewport(u8 x, u8 y, u8 width, u8 height);
void glClearColor(u8 red, u8 green, u8 blue, u8 alpha);
void glClearDepth(fixed12d3 depth);
void glClear(unsigned int mask);
void glEnable(int bits);
void glDisable(int bits);
void glAlphaFunc(int alphaThreshold);
void glBlendFunc(int src, int dst);
void glDepthMask(bool enabled);
void glDepthFunc(int func);
void glLight(int id, rgb color, v10 x, v10 y, v10 z);
void glMaterialf(GL_MATERIALS_ENUM mode, rgb color);
void glFogShift(int shift);
void glFogOffset(int offset);
void glFogDensity(int index, int density);
void glFogColor(u8 red, u8 green, u8 blue, u8 alpha);
void glGetFixed(GL_GET_ENUM param, int *f);
void glGetInt(GL_GET_ENUM param, int *i);
int glGetError(void);
void glCallList(const void *list);
void glResetTexture(void);

#ifdef __cplusplus
}
#endif
