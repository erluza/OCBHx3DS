// ctr_gl_shim.cpp -- libnds fixed-function GL compatibility layer on the
// Nintendo 3DS PICA200 (citro3d), using the renderer core copied from the
// upstream OptiCraft Heritage 3DS port (src/ctr/render).
//
// The DSi game/renderer keeps speaking its 256x192 DS GL API; this file
// collects immediate-mode vertices, translates DS fixed-point and palette
// texture conventions, and submits them through ds::draw(). The top screen
// is rendered at the native 400x240 (3D perspective widened to 16:9, 2D GUI
// adapted below), the bottom screen at 320x240 from the DSi software 2D
// canvas.

#include "ctr/ctr_bridge.h"
#include "nds.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <unordered_map>
#include <vector>

#include "ctr/render/DsMatrix.h"
#include "ctr/render/DsRender.h"
#include "ctr/render/DsTexture.h"
#include "platform/RenderAPI.h"
#include "platform/Log.h"

namespace
{
// ---- 32-byte Minecraft vertex layout consumed by DsRender.cpp --------------
struct CtrVertex
{
    float x, y, z;       // 0..11
    float u, v;          // 12..19
    u8 r, g, b, a;       // 20..23
    s8 nx, ny, nz, pad;  // 24..27
    s16 br0, br1;        // 28..31
};
static_assert(sizeof(CtrVertex) == 32, "DsRender expects a 32-byte vertex");

constexpr int kCtrTexRgba8 = 0x100; // native 3DS full-quality RGBA8 (not a DS GL format)

struct CtrTex
{
    int id = 0;
    int w = 0, h = 0;
    int type = 0;       // GL_RGB256 / GL_RGBA / kCtrTexRgba8
    int param = 0;
    bool hasData = false;
    bool picaValid = false;
    bool dirty = false;
    std::vector<u8> raw;        // indices (RGB256) or 16-bit ARGB1555 words (RGBA)
    std::vector<u8> rgba8;      // original RGBA8 pixels (kCtrTexRgba8)
    std::vector<u16> palette;   // RGB15 entries for RGB256
};

std::unordered_map<int, CtrTex> g_textures;
int g_nextTextureName = 1;
int g_boundTexture = 0;
bool g_glInitialized = false;

// GL state
bool g_inBegin = false;
GL_GLBEGIN_ENUM g_primitive = GL_TRIANGLES;
std::vector<CtrVertex> g_verts;

float g_curColor[4] = {1.0f, 1.0f, 1.0f, 1.0f};
float g_curU = 0.0f, g_curV = 0.0f;
float g_curNormal[3] = {0.0f, 0.0f, 1.0f};
float g_lastZ = 0.0f;

float g_clearColor[4] = {0.0f, 0.0f, 0.0f, 1.0f};
float g_clearDepth = 1.0f;
int g_viewport[4] = {0, 0, 256, 192};

// Polygon-format state (from that glPolyFmt).
u32 g_polyCullBits = 3; // POLY_CULL_NONE
u8 g_polyAlpha31 = 31;
bool g_polyFog = true;
bool g_polyLight0 = false;
bool g_polyLight1 = false;
bool g_polyTransSetDepth = true;
bool g_polyDepthEqual = false;

// Lights / material (approximate DS hardware lighting for RenderHelper paths)
float g_lightDir[4][3] = {{0, -1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, 1}};
float g_lightColor[4][3] = {{1, 1, 1}, {1, 1, 1}, {1, 1, 1}, {1, 1, 1}};
float g_materialColor[3] = {1.0f, 1.0f, 1.0f};

// Fog state fed by RenderAPI_DSI's fog hooks.
float g_fogDensity = 1.0f;
float g_fogStart = 0.0f;
float g_fogEnd = 8.0f;
int g_fogMode = 2; // Linear
float g_fogColor[3] = {0.0f, 0.0f, 0.0f};
float g_fogNear = 0.05f, g_fogFar = 128.0f;

// Native-resolution projection adaptation: DS logical 256x192 is 4:3, the
// 3DS top panel is 5:3. A perspective frustum is widened horizontally
// (x scale 4/5) so the full 400x240 panel shows more world without stretching.
constexpr float kTopW = 400.0f;
constexpr float kTopH = 240.0f;
float g_orthoXScale = 1.0f; // 2D GUI: full-panel mapping (tuned in phase 2)

constexpr int kBottomTexId = 0x7F0B0001; // private id outside GL texture range
std::vector<u8> g_bottomRgba(320 * 240 * 4);
std::vector<u32> g_bottomFlip(320 * 240);
bool g_bottomTextureReady = false;

inline float clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }
inline u8 f2b(float v) { return static_cast<u8>(clamp01(v) * 255.0f + 0.5f); }

void resetGlState()
{
    g_inBegin = false;
    g_verts.clear();
    g_curColor[0] = g_curColor[1] = g_curColor[2] = g_curColor[3] = 1.0f;
    g_curU = g_curV = 0.0f;
    g_curNormal[0] = g_curNormal[1] = 0.0f;
    g_curNormal[2] = 1.0f;
    g_clearColor[0] = g_clearColor[1] = g_clearColor[2] = 0.0f;
    g_clearColor[3] = 1.0f;
    g_clearDepth = 1.0f;
    g_viewport[0] = g_viewport[1] = 0;
    g_viewport[2] = 256;
    g_viewport[3] = 192;
    g_polyCullBits = 3;
    g_polyAlpha31 = 31;
    g_polyFog = true;
    g_polyLight0 = g_polyLight1 = false;
    g_polyTransSetDepth = true;
    g_polyDepthEqual = false;
    g_boundTexture = 0;
    g_ctrGfxControl = GL_TEXTURE_2D | GL_ALPHA_TEST | GL_BLEND | GL_FOG;
    g_ctrGfxAlphaTest = 3;
}

CtrTex *textureSlot(int name)
{
    auto it = g_textures.find(name);
    return it == g_textures.end() ? nullptr : &it->second;
}

void destroyPicaTexture(CtrTex &t)
{
    if (t.picaValid)
    {
        ds::texture::destroy(t.id);
        t.picaValid = false;
    }
    t.dirty = false;
}

void rebuildTexture(CtrTex &t)
{
    if (t.w <= 0 || t.h <= 0 || !t.hasData)
        return;
    const int count = t.w * t.h;
    std::vector<u32> flipped(static_cast<std::size_t>(count));
    const bool transparent0 = (t.param & GL_TEXTURE_COLOR0_TRANSPARENT) != 0;
    if (t.type == kCtrTexRgba8)
    {
        // Full-quality source pixels straight from the PNG decoder: no DS
        // 5-5-5 or palette quantization anywhere on the 3DS path.
        const u8 *src = t.rgba8.data();
        for (int y = 0; y < t.h; ++y)
        {
            const u8 *srcRow = src + static_cast<std::size_t>(y) * t.w * 4;
            u32 *dstRow = flipped.data() + static_cast<std::size_t>(t.h - 1 - y) * t.w;
            for (int x = 0; x < t.w; ++x)
            {
                const u8 r = srcRow[x * 4 + 0];
                const u8 g = srcRow[x * 4 + 1];
                const u8 b = srcRow[x * 4 + 2];
                const u8 a = srcRow[x * 4 + 3];
                dstRow[x] = (static_cast<u32>(a) << 24) | (static_cast<u32>(b) << 16) |
                            (static_cast<u32>(g) << 8) | static_cast<u32>(r);
            }
        }
    }
    else if (t.type == GL_RGB256)
    {
        const u8 *idx = t.raw.data();
        const u16 *pal = t.palette.data();
        const int palCount = static_cast<int>(t.palette.size());
        for (int y = 0; y < t.h; ++y)
        {
            const u8 *srcRow = idx + static_cast<std::size_t>(y) * t.w;
            u32 *dstRow = flipped.data() + static_cast<std::size_t>(t.h - 1 - y) * t.w;
            for (int x = 0; x < t.w; ++x)
            {
                const unsigned i = srcRow[x];
                if (i == 0 && transparent0)
                {
                    dstRow[x] = 0u;
                    continue;
                }
                const u16 c = (static_cast<int>(i) < palCount) ? pal[static_cast<int>(i)] : 0u;
                const unsigned r = static_cast<unsigned>(((c & 31u) << 3) | ((c & 31u) >> 2));
                const unsigned g = static_cast<unsigned>((((c >> 5) & 31u) << 3) | (((c >> 5) & 31u) >> 2));
                const unsigned b = static_cast<unsigned>((((c >> 10) & 31u) << 3) | (((c >> 10) & 31u) >> 2));
                // DsTexture upload expects game words (A<<24)|(B<<16)|(G<<8)|R.
                dstRow[x] = (255u << 24) | (b << 16) | (g << 8) | r;
            }
        }
    }
    else // GL_RGBA: 16-bit DS direct colour words (bit15 alpha, 5-5-5 RGB)
    {
        const u16 *words = reinterpret_cast<const u16 *>(t.raw.data());
        for (int y = 0; y < t.h; ++y)
        {
            const u16 *srcRow = words + static_cast<std::size_t>(y) * t.w;
            u32 *dstRow = flipped.data() + static_cast<std::size_t>(t.h - 1 - y) * t.w;
            for (int x = 0; x < t.w; ++x)
            {
                const u16 w = srcRow[x];
                const unsigned r = static_cast<unsigned>(((w & 31u) << 3) | ((w & 31u) >> 2));
                const unsigned g = static_cast<unsigned>((((w >> 5) & 31u) << 3) | (((w >> 5) & 31u) >> 2));
                const unsigned b = static_cast<unsigned>((((w >> 10) & 31u) << 3) | (((w >> 10) & 31u) >> 2));
                const unsigned a = (w & 0x8000u) ? 255u : 0u;
                dstRow[x] = (a << 24) | (b << 16) | (g << 8) | r;
            }
        }
    }

    if (!t.picaValid || !ds::texture::exists(t.id))
    {
        if (!ds::texture::allocate(t.id, t.w, t.h))
        {
            t.dirty = false;
            return;
        }
        t.picaValid = true;
    }
    ds::texture::upload(t.id, 0, 0, t.w, t.h, flipped.data());
    const bool clamp = (t.param & (GL_TEXTURE_WRAP_S | GL_TEXTURE_WRAP_T)) == 0;
    ds::texture::setParameters(t.id, false, clamp);
    t.dirty = false;
}

void ensureBoundTextureReady()
{
    CtrTex *t = textureSlot(g_boundTexture);
    if (t != nullptr && t->dirty)
        rebuildTexture(*t);
}

void submitVertices()
{
    if (g_verts.empty())
        return;
    ensureBoundTextureReady();

    RenderPrimitive prim = RenderPrimitive::Triangles;
    switch (g_primitive)
    {
    case GL_QUADS:
        prim = RenderPrimitive::Quads;
        break;
    case GL_TRIANGLES:
        prim = RenderPrimitive::Triangles;
        break;
    case GL_TRIANGLE_STRIP:
        prim = RenderPrimitive::TriangleStrip;
        break;
    default:
        prim = RenderPrimitive::Triangles;
        break;
    }

    const float *ptop = ds::matrix::projectionTop();
    const bool perspective = std::fabs(ptop[11]) > 0.25f || std::fabs(ptop[15]) < 0.5f;

    ds::GpuState state;
    const bool polyBlend = g_polyAlpha31 < 31;
    state.blend = polyBlend;
    state.blendSrc = RenderBlendFactor::SrcAlpha;
    state.blendDst = RenderBlendFactor::OneMinusSrcAlpha;
    // 2D orthographic passes (GUI, HUD, title screen) rely on submission order
    // on the DSi backend; drawing them with depth test off avoids same-depth
    // overlap rejections on PICA201 and matches the DSi's front-slice look.
    state.depthTest = perspective;
    // DS: opaque polygons always write depth; translucent ones only with
    // POLY_TRANS_SET_DEPTH.
    state.depthWrite = perspective ? (polyBlend ? g_polyTransSetDepth : true) : false;
    state.depthFunc = g_polyDepthEqual ? RenderCompare::Equal : RenderCompare::Less;

    state.alphaTest = (g_ctrGfxControl & GL_ALPHA_TEST) != 0;
    state.alphaFunc = RenderCompare::Greater;
    state.alphaRef = static_cast<float>(g_ctrGfxAlphaTest & 31u) / 31.0f;

    const bool cullFront = g_polyCullBits == 1;
    const bool cullBack = g_polyCullBits == 2;
    state.cullFace = cullFront || cullBack;
    state.cullFaceMode = cullFront ? RenderFace::Front : RenderFace::Back;
    state.colorWriteR = state.colorWriteG = state.colorWriteB = state.colorWriteA = true;

    CtrTex *bound = textureSlot(g_boundTexture);
    const bool texEnabled = (g_ctrGfxControl & GL_TEXTURE_2D) != 0 && bound != nullptr &&
                            bound->picaValid && !bound->dirty;
    state.texture2d = texEnabled;
    state.boundTexture = texEnabled ? g_boundTexture : 0;

    // Fog
    state.fogEnabled = (g_ctrGfxControl & GL_FOG) != 0 && g_polyFog;
    state.fogMode = static_cast<RenderFogMode>(g_fogMode >= 0 && g_fogMode <= 3 ? g_fogMode : 2);
    state.fogStart = g_fogStart;
    state.fogEnd = g_fogEnd;
    state.fogDensity = g_fogDensity;
    const u32 fcA = 255u;
    const u32 fcB = f2b(g_fogColor[2]);
    const u32 fcG = f2b(g_fogColor[1]);
    const u32 fcR = f2b(g_fogColor[0]);
    state.fogColor = (fcA << 24) | (fcB << 16) | (fcG << 8) | fcR;
    state.projectionNear = g_fogNear;
    state.projectionFar = g_fogFar;
    state.currentColor[0] = g_curColor[0];
    state.currentColor[1] = g_curColor[1];
    state.currentColor[2] = g_curColor[2];
    state.currentColor[3] = g_curColor[3];

    // Adapt the logical 256x192 projection to the 400x240 top panel.
    ds::setProjectionXScale(perspective ? (256.0f / 192.0f) / (kTopW / kTopH) : g_orthoXScale);

    RenderInterleavedMesh mesh;
    mesh.data = g_verts.data();
    mesh.stride = static_cast<int>(sizeof(CtrVertex));
    mesh.first = 0;
    mesh.count = static_cast<int>(g_verts.size());
    mesh.primitive = prim;
    mesh.positionShort = false;
    mesh.hasTexture = texEnabled;
    mesh.texCoordOffset = 12;
    mesh.hasColor = true;
    mesh.colorOffset = 20;
    mesh.hasNormals = false;
    mesh.normalOffset = 0;
    mesh.hasBrightness = false;
    mesh.brightnessOffset = 0;
    ds::draw(mesh, state);
    g_verts.clear();
}

void drawBottomPanel()
{
    if (!ds::keyboardBottomBegin())
        return;

    ctrPlatformRenderBottom(g_bottomRgba.data());
    // Flip vertically to match the sampler's V=0-at-last-row convention used
    // by the copied shader/texture store (same flip as every top texture).
    for (int y = 0; y < 240; ++y)
        std::memcpy(g_bottomFlip.data() + static_cast<std::size_t>(239 - y) * 320,
                    g_bottomRgba.data() + static_cast<std::size_t>(y) * 320 * 4, 320 * 4);
    if (!g_bottomTextureReady || !ds::texture::exists(kBottomTexId))
    {
        if (ds::texture::allocate(kBottomTexId, 320, 240))
        {
            ds::texture::setParameters(kBottomTexId, false, true);
            g_bottomTextureReady = true;
        }
    }
    if (g_bottomTextureReady)
        ds::texture::upload(kBottomTexId, 0, 0, 320, 240, g_bottomFlip.data());

    // Save the game's matrices and modes while drawing the full-panel quad.
    const RenderMatrixMode savedMode = ds::matrix::currentMode();
    ds::matrix::setMode(RenderMatrixMode::Projection);
    ds::matrix::push();
    ds::matrix::loadIdentity();
    ds::matrix::ortho(0.0, 320.0, 240.0, 0.0, 1000.0, 3000.0);
    ds::matrix::setMode(RenderMatrixMode::ModelView);
    ds::matrix::push();
    ds::matrix::loadIdentity();
    ds::matrix::translate(0.0f, 0.0f, -2000.0f);

    CtrVertex q[4] = {
        {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 255, 255, 255, 255, 0, 0, 0, 0, 0, 0},
        {320.0f, 0.0f, 0.0f, 1.0f, 0.0f, 255, 255, 255, 255, 0, 0, 0, 0, 0, 0},
        {320.0f, 240.0f, 0.0f, 1.0f, 1.0f, 255, 255, 255, 255, 0, 0, 0, 0, 0, 0},
        {0.0f, 240.0f, 0.0f, 0.0f, 1.0f, 255, 255, 255, 255, 0, 0, 0, 0, 0, 0},
    };
    ds::GpuState st;
    st.texture2d = true;
    st.boundTexture = kBottomTexId;
    st.blend = false;
    st.depthTest = false;
    st.depthWrite = false;
    st.alphaTest = false;
    st.cullFace = false;
    st.fogEnabled = false;
    RenderInterleavedMesh mesh;
    mesh.data = q;
    mesh.stride = static_cast<int>(sizeof(CtrVertex));
    mesh.first = 0;
    mesh.count = 4;
    mesh.primitive = RenderPrimitive::Quads;
    mesh.positionShort = false;
    mesh.hasTexture = true;
    mesh.texCoordOffset = 12;
    mesh.hasColor = true;
    mesh.colorOffset = 20;
    mesh.hasNormals = false;
    mesh.hasBrightness = false;
    ds::setProjectionXScale(1.0f);
    ds::draw(mesh, st);

    ds::matrix::pop(); // modelview
    ds::matrix::setMode(RenderMatrixMode::Projection);
    ds::matrix::pop(); // projection
    ds::matrix::setMode(savedMode);
    ds::keyboardBottomEnd();
}

void emitVertex(float x, float y, float z)
{
    if (!g_inBegin)
        return;
    CtrVertex v;
    v.x = x;
    v.y = y;
    v.z = z;
    v.u = g_curU;
    v.v = g_curV;

    float r = g_curColor[0], g = g_curColor[1], b = g_curColor[2];
    // Approximate DS hardware directional lighting (RenderHelper's standard
    // item lighting path): gentle two-light shading so lit models keep depth.
    if (g_polyLight0 || g_polyLight1)
    {
        float nx = g_curNormal[0], ny = g_curNormal[1], nz = g_curNormal[2];
        float len = std::sqrt(nx * nx + ny * ny + nz * nz);
        if (len < 1e-4f) { nx = 0.0f; ny = 0.0f; nz = 1.0f; len = 1.0f; }
        nx /= len; ny /= len; nz /= len;
        float lit = 0.62f;
        for (int i = 0; i < 2; ++i)
        {
            if ((i == 0 && !g_polyLight0) || (i == 1 && !g_polyLight1))
                continue;
            const float ndl = -(nx * g_lightDir[i][0] + ny * g_lightDir[i][1] + nz * g_lightDir[i][2]);
            if (ndl > 0.0f)
            {
                lit += 0.38f * ndl * ((g_lightColor[i][0] + g_lightColor[i][1] + g_lightColor[i][2]) / 3.0f);
            }
        }
        if (lit > 1.25f) lit = 1.25f;
        r *= lit * g_materialColor[0];
        g *= lit * g_materialColor[1];
        b *= lit * g_materialColor[2];
    }

    v.r = f2b(r);
    v.g = f2b(g);
    v.b = f2b(b);
    // DS polygon alpha comes from glPolyFmt(POLY_ALPHA(n)), 5-bit; blend off
    // means opaque (RenderAPI_DSI already folds that into the poly format).
    v.a = static_cast<u8>((static_cast<unsigned>(g_polyAlpha31) * 255u + 15u) / 31u);
    // Weak normals just for completeness.
    v.nx = static_cast<s8>(std::max(-127.0f, std::min(127.0f, g_curNormal[0] * 127.0f)));
    v.ny = static_cast<s8>(std::max(-127.0f, std::min(127.0f, g_curNormal[1] * 127.0f)));
    v.nz = static_cast<s8>(std::max(-127.0f, std::min(127.0f, g_curNormal[2] * 127.0f)));
    v.pad = 0;
    v.br0 = 0;
    v.br1 = 0;
    g_verts.push_back(v);
}
}

// ---- bridge hooks ----------------------------------------------------------

void ctrGlInitState()
{
    if (!ds::init())
    {
        MC_LOG_ERROR("dsi", "3DS citro3d renderer init failed\n");
        return;
    }
    ds::matrix::resetAll();
    resetGlState();
    g_glInitialized = true;
}

void ctrGlSetColor3f(float r, float g, float b)
{
    g_curColor[0] = r;
    g_curColor[1] = g;
    g_curColor[2] = b;
}

void ctrGlSetNormal3f(float x, float y, float z)
{
    g_curNormal[0] = x;
    g_curNormal[1] = y;
    g_curNormal[2] = z;
}

void ctrGlClearState(unsigned int mask)
{
    if (!g_glInitialized)
        return;
    ds::setClearColor(g_clearColor[0], g_clearColor[1], g_clearColor[2], g_clearColor[3]);
    ds::setClearDepth(g_clearDepth);
    ds::clear(mask);
}

void ctrGlFlushState()
{
    if (!g_glInitialized)
        return;
    if (g_inBegin && !g_verts.empty())
    {
        g_inBegin = false;
        submitVertices();
    }
    drawBottomPanel();
    ds::submitFrame();
}

void ctrGlSetFogParam(int which, float value)
{
    if (which == 0) g_fogDensity = value;
    else if (which == 1) g_fogStart = value;
    else if (which == 2) g_fogEnd = value;
}

void ctrGlSetFogMode(int mode) { g_fogMode = mode; }

void ctrGlSetFogColor(float r, float g, float b)
{
    g_fogColor[0] = r;
    g_fogColor[1] = g;
    g_fogColor[2] = b;
}

void ctrGlSetFogFrustum(float nearValue, float farValue)
{
    g_fogNear = nearValue;
    g_fogFar = farValue;
}

bool ctrGlMatrixError() { return false; }

bool ctrGlUploadTextureRgba(int name, int width, int height, const unsigned char *rgba, bool clamp, bool blur)
{
    if (name <= 0 || width <= 0 || height <= 0 || !rgba)
        return false;
    if (!g_glInitialized)
        ctrGlInitState();
    CtrTex &t = g_textures[name];
    const int oldId = t.id;
    t.id = name;
    t.w = width;
    t.h = height;
    t.type = kCtrTexRgba8;
    t.param = clamp ? 0 : (GL_TEXTURE_WRAP_S | GL_TEXTURE_WRAP_T);
    t.rgba8.assign(rgba, rgba + static_cast<std::size_t>(width) * height * 4);
    t.raw.clear();
    t.palette.clear();
    t.hasData = true;
    t.dirty = true;
    (void)oldId; (void)blur;
    return true;
}

// ---- libnds videoGL API ----------------------------------------------------

extern "C" {

int glInit(void)
{
    if (!g_glInitialized)
        ctrGlInitState();
    ds::matrix::resetAll();
    resetGlState();
    return 1;
}

void glResetTextures(void)
{
    for (auto &kv : g_textures)
    {
        destroyPicaTexture(kv.second);
        kv.second = CtrTex();
    }
    if (g_bottomTextureReady)
    {
        ds::texture::destroy(kBottomTexId);
        g_bottomTextureReady = false;
    }
    g_boundTexture = 0;
}

void glResetMatrixStack(void)
{
    const RenderMatrixMode mode = ds::matrix::currentMode();
    ds::matrix::setMode(RenderMatrixMode::ModelView);
    ds::matrix::loadIdentity();
    ds::matrix::setMode(RenderMatrixMode::Projection);
    ds::matrix::loadIdentity();
    ds::matrix::setMode(RenderMatrixMode::Texture);
    ds::matrix::loadIdentity();
    ds::matrix::setMode(mode);
}

void glFlush(u8 mode)
{
    (void)mode;
    ctrGlFlushState();
}

int glBindTexture(int target, int name)
{
    (void)target;
    if (name <= 0)
    {
        g_boundTexture = 0;
        g_ctrGfxTexFormat = 0;
        return 1;
    }
    CtrTex &t = g_textures[name];
    if (t.id == 0)
        t.id = name;
    g_boundTexture = name;
    ensureBoundTextureReady();
    if (t.picaValid && t.w > 0 && t.h > 0)
    {
        auto lg = [](int v) { int n = 0; while ((1 << (n + 1)) <= v) ++n; return n; };
        g_ctrGfxTexFormat = static_cast<u32>(((lg(t.w) - 3) << 20) | ((lg(t.h) - 3) << 23) |
                                             ((t.type & 7) << 26) | 1u);
    }
    else
        g_ctrGfxTexFormat = 0;
    return 1;
}

int glGenTextures(int n, int *names)
{
    if (!names || n <= 0)
        return 0;
    for (int i = 0; i < n; ++i)
    {
        const int name = g_nextTextureName++;
        names[i] = name;
        CtrTex t;
        t.id = name;
        g_textures[name] = t;
    }
    return 1;
}

int glDeleteTextures(int n, int *names)
{
    if (!names)
        return 0;
    for (int i = 0; i < n; ++i)
    {
        const int name = names[i];
        if (name <= 0)
            continue;
        auto it = g_textures.find(name);
        if (it != g_textures.end())
        {
            destroyPicaTexture(it->second);
            g_textures.erase(it);
        }
        if (g_boundTexture == name)
            g_boundTexture = 0;
        names[i] = 0;
    }
    return 1;
}

int glTexImage2D(int target, int empty1, GL_TEXTURE_TYPE_ENUM type, int sizeX, int sizeY,
                 int empty2, int param, const void *texture)
{
    (void)target; (void)empty1; (void)empty2;
    if (g_boundTexture <= 0 || !texture)
        return 0;
    // DS GL requires exact power-of-two sizes 8..1024; keep that contract
    // (the DSi backend relies on rejection for invalid sizes/VRAM-full cases).
    auto isPot = [](int v) { return v >= 8 && v <= 1024 && (v & (v - 1)) == 0; };
    if (!isPot(sizeX) || !isPot(sizeY))
        return 0;
    if (type != GL_RGB256 && type != GL_RGBA && type != GL_RGB)
        return 0;

    CtrTex &t = g_textures[g_boundTexture];
    if (t.id == 0)
        t.id = g_boundTexture;
    t.w = sizeX;
    t.h = sizeY;
    t.type = (type == GL_RGB) ? GL_RGBA : static_cast<int>(type);
    t.param = param;
    t.hasData = true;
    const std::size_t pixels = static_cast<std::size_t>(sizeX) * static_cast<std::size_t>(sizeY);
    if (type == GL_RGB256)
    {
        t.raw.assign(static_cast<const u8 *>(texture), static_cast<const u8 *>(texture) + pixels);
        if (t.palette.empty())
            t.palette.assign(256, 0);
    }
    else
    {
        t.raw.resize(pixels * 2);
        std::memcpy(t.raw.data(), texture, pixels * 2);
    }
    t.dirty = true;
    return 1;
}

int glTexImageNtr2D(GL_TEXTURE_TYPE_ENUM type, int sizeX, int sizeY, int param,
                    const void *texture, const void *textureExt)
{
    (void)textureExt;
    return glTexImage2D(0, 0, type, sizeX, sizeY, 0, param, texture);
}

int glColorTableNtr(size_t num_colors, const void *table)
{
    if (g_boundTexture <= 0 || !table || num_colors == 0)
        return 0;
    CtrTex &t = g_textures[g_boundTexture];
    t.palette.assign(static_cast<const u16 *>(table), static_cast<const u16 *>(table) + num_colors);
    if (t.palette.size() < 256)
        t.palette.resize(256, 0);
    t.dirty = true;
    return 1;
}

int glTexParameter(int target, int param)
{
    (void)target;
    if (g_boundTexture <= 0)
        return 0;
    CtrTex &t = g_textures[g_boundTexture];
    const int oldParam = t.param;
    t.param = param;
    if (t.picaValid)
    {
        const bool clamp = (param & (GL_TEXTURE_WRAP_S | GL_TEXTURE_WRAP_T)) == 0;
        ds::texture::setParameters(t.id, false, clamp);
    }
    // Parameter-only updates (wrap/clamp, re-applied every frame to the menu
    // panorama) must not trigger a full texture re-upload. Only the palette
    // transparency bit changes what the RGB256 path uploads.
    if (t.type == GL_RGB256 && ((oldParam ^ param) & GL_TEXTURE_COLOR0_TRANSPARENT) != 0)
        t.dirty = true;
    return 1;
}

u32 glGetTexParameter(void)
{
    if (g_boundTexture <= 0)
        return 0;
    CtrTex *t = textureSlot(g_boundTexture);
    if (!t || !t->picaValid || t->w <= 0 || t->h <= 0)
        return 0;
    auto lg = [](int v) { int n = 0; while ((1 << (n + 1)) <= v) ++n; return n; };
    return static_cast<u32>(((lg(t->w) - 3) << 20) | ((lg(t->h) - 3) << 23) | ((t->type & 7) << 26) | 1u);
}

void *glGetTexturePointer(int name)
{
    CtrTex *t = textureSlot(name);
    if (!t || !t->hasData)
        return nullptr;
    return t->raw.data();
}

void glTexCoord2f(float s, float t)
{
    g_curU = s;
    g_curV = t;
}

void glTexCoord2t16(t16 u, t16 v)
{
    CtrTex *t = textureSlot(g_boundTexture);
    const int w = (t && t->w > 0) ? t->w : 256;
    const int h = (t && t->h > 0) ? t->h : 256;
    g_curU = static_cast<float>(u) / (16.0f * static_cast<float>(w));
    g_curV = static_cast<float>(v) / (16.0f * static_cast<float>(h));
}

void glTexCoord2i(t16 u, t16 v)
{
    CtrTex *t = textureSlot(g_boundTexture);
    const int w = (t && t->w > 0) ? t->w : 256;
    const int h = (t && t->h > 0) ? t->h : 256;
    g_curU = static_cast<float>(u) / static_cast<float>(w);
    g_curV = static_cast<float>(v) / static_cast<float>(h);
}

void glTexCoord2f32(int32_t u, int32_t v)
{
    CtrTex *t = textureSlot(g_boundTexture);
    const int w = (t && t->w > 0) ? t->w : 256;
    const int h = (t && t->h > 0) ? t->h : 256;
    g_curU = (static_cast<float>(u) / 4096.0f) / static_cast<float>(w);
    g_curV = (static_cast<float>(v) / 4096.0f) / static_cast<float>(h);
}

void glVertex3f(float x, float y, float z)
{
    g_lastZ = z;
    emitVertex(x, y, z);
}

void glVertex3v16(v16 x, v16 y, v16 z)
{
    g_lastZ = static_cast<float>(z) / 4096.0f;
    emitVertex(static_cast<float>(x) / 4096.0f, static_cast<float>(y) / 4096.0f,
               static_cast<float>(z) / 4096.0f);
}

void glVertex2v16(v16 x, v16 y)
{
    emitVertex(static_cast<float>(x) / 4096.0f, static_cast<float>(y) / 4096.0f, g_lastZ);
}

void glColor3b(uint8_t red, uint8_t green, uint8_t blue)
{
    g_curColor[0] = static_cast<float>(red) / 255.0f;
    g_curColor[1] = static_cast<float>(green) / 255.0f;
    g_curColor[2] = static_cast<float>(blue) / 255.0f;
    g_ctrGfxColor = RGB15(red >> 3, green >> 3, blue >> 3);
}

void glColor3f(float red, float green, float blue)
{
    g_curColor[0] = clamp01(red);
    g_curColor[1] = clamp01(green);
    g_curColor[2] = clamp01(blue);
    g_ctrGfxColor = RGB15(static_cast<int>(g_curColor[0] * 31.0f + 0.5f),
                          static_cast<int>(g_curColor[1] * 31.0f + 0.5f),
                          static_cast<int>(g_curColor[2] * 31.0f + 0.5f));
}

void glColor4f(float red, float green, float blue, float alpha)
{
    glColor3f(red, green, blue);
    g_curColor[3] = clamp01(alpha);
}

void glColor(rgb color)
{
    glColor3f(static_cast<float>(color & 31u) / 31.0f,
              static_cast<float>((color >> 5) & 31u) / 31.0f,
              static_cast<float>((color >> 10) & 31u) / 31.0f);
}

void glNormal3f(float x, float y, float z)
{
    g_curNormal[0] = x;
    g_curNormal[1] = y;
    g_curNormal[2] = z;
    g_ctrGfxNormal = NORMAL_PACK(floattov10(x), floattov10(y), floattov10(z));
}

void glNormal(u32 normal)
{
    auto sign10 = [](u32 v) -> float {
        const int s = static_cast<int>(v & 0x3FFu);
        const int signedv = (s & 0x200) ? (s - 0x400) : s;
        return static_cast<float>(signedv) / 512.0f;
    };
    glNormal3f(sign10(normal), sign10(normal >> 10), sign10(normal >> 20));
}

void glBegin(GL_GLBEGIN_ENUM mode)
{
    g_inBegin = true;
    g_primitive = mode;
    g_verts.clear();
}

void glEnd(void)
{
    if (!g_inBegin)
        return;
    g_inBegin = false;
    submitVertices();
}

void glPolyFmt(u32 params)
{
    g_ctrGfxPolyFormat = params;
    g_polyCullBits = (params >> 6) & 3u;
    g_polyAlpha31 = static_cast<u8>((params >> 16) & 31u);
    g_polyFog = (params & POLY_FOG) != 0;
    g_polyLight0 = (params & POLY_FORMAT_LIGHT0) != 0;
    g_polyLight1 = (params & POLY_FORMAT_LIGHT1) != 0;
    g_polyTransSetDepth = (params & POLY_TRANS_SET_DEPTH) != 0;
    g_polyDepthEqual = (params & POLY_DEPTH_TEST_EQUAL) != 0;
}

void glMatrixMode(GL_MATRIX_MODE_ENUM mode)
{
    switch (mode)
    {
    case GL_PROJECTION:
        ds::matrix::setMode(RenderMatrixMode::Projection);
        break;
    case GL_TEXTURE:
        ds::matrix::setMode(RenderMatrixMode::Texture);
        break;
    case GL_MODELVIEW:
    case GL_POSITION:
    default:
        ds::matrix::setMode(RenderMatrixMode::ModelView);
        break;
    }
}

void glLoadIdentity(void) { ds::matrix::loadIdentity(); }

void glLoadMatrix4x4(const m4x4 *m)
{
    if (!m)
        return;
    float f[16];
    for (int i = 0; i < 16; ++i)
        f[i] = static_cast<float>(m->m[i]) / 4096.0f;
    ds::matrix::loadMatrix(f);
}

void glPushMatrix(void) { ds::matrix::push(); }
void glPopMatrix(int num)
{
    for (int i = 0; i < num; ++i)
        ds::matrix::pop();
}

void glTranslatef32(int x, int y, int z)
{
    ds::matrix::translate(static_cast<float>(x) / 4096.0f, static_cast<float>(y) / 4096.0f,
                          static_cast<float>(z) / 4096.0f);
}
void glTranslate3f32(int x, int y, int z) { glTranslatef32(x, y, z); }
void glTranslatef(float x, float y, float z) { ds::matrix::translate(x, y, z); }

void glScalef32(int x, int y, int z)
{
    ds::matrix::scale(static_cast<float>(x) / 4096.0f, static_cast<float>(y) / 4096.0f,
                      static_cast<float>(z) / 4096.0f);
}
void glScalef(float x, float y, float z) { ds::matrix::scale(x, y, z); }

void glRotateXi(int angle)
{
    ds::matrix::rotate(static_cast<float>(angle) * (360.0f / 32768.0f), 1.0f, 0.0f, 0.0f);
}
void glRotateYi(int angle)
{
    ds::matrix::rotate(static_cast<float>(angle) * (360.0f / 32768.0f), 0.0f, 1.0f, 0.0f);
}
void glRotateZi(int angle)
{
    ds::matrix::rotate(static_cast<float>(angle) * (360.0f / 32768.0f), 0.0f, 0.0f, 1.0f);
}
void glRotatef32i(int angle, int x, int y, int z)
{
    ds::matrix::rotate(static_cast<float>(angle) * (360.0f / 32768.0f),
                       static_cast<float>(x) / 4096.0f, static_cast<float>(y) / 4096.0f,
                       static_cast<float>(z) / 4096.0f);
}
void glRotatef(float angle, float x, float y, float z)
{
    ds::matrix::rotate(angle, x, y, z);
}

void glFrustumf32(int left, int right, int bottom, int top, int near, int far)
{
    ds::matrix::frustum(left / 4096.0, right / 4096.0, bottom / 4096.0, top / 4096.0,
                        near / 4096.0, far / 4096.0);
}

void glOrthof32(int left, int right, int bottom, int top, int zNear, int zFar)
{
    ds::matrix::ortho(left / 4096.0, right / 4096.0, bottom / 4096.0, top / 4096.0,
                      zNear / 4096.0, zFar / 4096.0);
}

void glViewport(u8 x, u8 y, u8 width, u8 height)
{
    g_viewport[0] = x;
    g_viewport[1] = y;
    g_viewport[2] = static_cast<int>(width) + 1;
    g_viewport[3] = static_cast<int>(height) + 1;
    g_ctrGfxViewport[0] = x;
    g_ctrGfxViewport[1] = y;
    g_ctrGfxViewport[2] = width;
    g_ctrGfxViewport[3] = height;
}

void glClearColor(u8 red, u8 green, u8 blue, u8 alpha)
{
    g_clearColor[0] = static_cast<float>(red) / 31.0f;
    g_clearColor[1] = static_cast<float>(green) / 31.0f;
    g_clearColor[2] = static_cast<float>(blue) / 31.0f;
    g_clearColor[3] = static_cast<float>(alpha) / 31.0f;
    g_ctrGfxClearColor = RGB15(red, green, blue);
}

void glClearDepth(fixed12d3 depth)
{
    g_clearDepth = static_cast<float>(depth) / 32767.0f;
    g_ctrGfxClearDepth = depth;
}

void glClear(unsigned int mask)
{
    ctrGlClearState(mask);
}

void glEnable(int bits)
{
    g_ctrGfxControl |= static_cast<u32>(bits);
}

void glDisable(int bits)
{
    g_ctrGfxControl &= ~static_cast<u32>(bits);
}

void glAlphaFunc(int alphaThreshold)
{
    g_ctrGfxAlphaTest = static_cast<u32>(alphaThreshold & 31);
}

void glBlendFunc(int src, int dst)
{
    (void)src;
    (void)dst;
}

void glDepthMask(bool enabled)
{
    g_polyTransSetDepth = enabled;
}

void glDepthFunc(int func)
{
    (void)func;
}

void glLight(int id, rgb color, v10 x, v10 y, v10 z)
{
    if (id < 0 || id > 3)
        return;
    g_lightColor[id][0] = static_cast<float>(color & 31u) / 31.0f;
    g_lightColor[id][1] = static_cast<float>((color >> 5) & 31u) / 31.0f;
    g_lightColor[id][2] = static_cast<float>((color >> 10) & 31u) / 31.0f;
    g_lightDir[id][0] = static_cast<float>(x) / 512.0f;
    g_lightDir[id][1] = static_cast<float>(y) / 512.0f;
    g_lightDir[id][2] = static_cast<float>(z) / 512.0f;
}

void glMaterialf(GL_MATERIALS_ENUM mode, rgb color)
{
    if (mode == GL_AMBIENT_AND_DIFFUSE || mode == GL_DIFFUSE || mode == GL_AMBIENT)
    {
        g_materialColor[0] = static_cast<float>(color & 31u) / 31.0f;
        g_materialColor[1] = static_cast<float>((color >> 5) & 31u) / 31.0f;
        g_materialColor[2] = static_cast<float>((color >> 10) & 31u) / 31.0f;
    }
}

void glFogShift(int) {}
void glFogOffset(int) {}
void glFogDensity(int index, int density)
{
    if (index >= 0 && index < 32)
        g_ctrGfxFogTable[index] = static_cast<u16>(density & 0x7F);
}
void glFogColor(u8 red, u8 green, u8 blue, u8 alpha)
{
    (void)alpha;
    g_fogColor[0] = static_cast<float>(red) / 31.0f;
    g_fogColor[1] = static_cast<float>(green) / 31.0f;
    g_fogColor[2] = static_cast<float>(blue) / 31.0f;
}

void glGetFixed(GL_GET_ENUM param, int *f)
{
    if (!f)
        return;
    float m[16] = {};
    switch (param)
    {
    case GL_GET_MATRIX_POSITION:
        ds::matrix::get(RenderMatrixQuery::ModelView, m);
        break;
    case GL_GET_MATRIX_PROJECTION:
        ds::matrix::get(RenderMatrixQuery::Projection, m);
        break;
    case GL_GET_MATRIX_CLIP:
    {
        float mv[16], pr[16];
        ds::matrix::get(RenderMatrixQuery::ModelView, mv);
        ds::matrix::get(RenderMatrixQuery::Projection, pr);
        for (int c = 0; c < 4; ++c)
            for (int r = 0; r < 4; ++r)
            {
                float sum = 0.0f;
                for (int k = 0; k < 4; ++k)
                    sum += pr[k * 4 + r] * mv[c * 4 + k];
                m[c * 4 + r] = sum;
            }
        break;
    }
    default:
        return;
    }
    for (int i = 0; i < 16; ++i)
        f[i] = static_cast<int>(m[i] * 4096.0f);
}

void glGetInt(GL_GET_ENUM param, int *i)
{
    if (!i)
        return;
    switch (param)
    {
    case GL_GET_VIEWPORT:
        i[0] = g_viewport[0];
        i[1] = g_viewport[1];
        i[2] = g_viewport[2];
        i[3] = g_viewport[3];
        break;
    case GL_GET_TEXTURE_WIDTH:
    {
        CtrTex *t = textureSlot(g_boundTexture);
        *i = (t && t->w > 0) ? t->w : 0;
        break;
    }
    case GL_GET_TEXTURE_HEIGHT:
    {
        CtrTex *t = textureSlot(g_boundTexture);
        *i = (t && t->h > 0) ? t->h : 0;
        break;
    }
    case GL_GET_POLYGON_RAM_COUNT:
    case GL_GET_VERTEX_RAM_COUNT:
    default:
        *i = 0;
        break;
    }
}

int glGetError(void) { return 0; }

void glCallList(const void *list)
{
    (void)list;
}

void glResetTexture(void) {}

} // extern "C"
