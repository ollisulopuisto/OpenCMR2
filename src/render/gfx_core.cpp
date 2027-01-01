#include "render/fog_camera.h"
#include "render/dust_volume_math.h"
#include "render/touch_overlay.h"
// The renderer's front end: the gfx.h state machine, CPU copies of textures
// and vertex buffers, and the recording of each frame for the executor.

#include "platform/platform.h"
#include "port/sys.h"
#include "port/input.h"
#include "port/diagnostics.h"
#include "render/gfx_internal.h"
#include "render/motion_blur_limits.h"

#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <unordered_map>

namespace {

GfxExecutor *s_executor;
GfxDrawState s_state;
bool s_stateDirty = true;
// Lazy clip inputs for the CPU reflection cull; unrelated draw state does not affect them.
bool s_clipDirty = true;
GfxMatrix s_clipMatrix;
float s_clipKx, s_clipKy;
GfxFrame s_frame;
GfxReadback s_readback;
std::vector<GfxTexture *> s_textures;     // every live texture (not face views)
int s_width = 640, s_height = 480;
GfxTexture *s_target;
std::vector<std::pair<GfxDrawState, GfxTexture *>> s_savedStates;
std::vector<std::pair<int, int>> s_modes;
uint32_t s_presentedFrames = 1;     // frames presented (vertex buffer ages)
uint32_t s_record = 1;              // recordings run (presented or flushed)

// OpenCMR2: statistics of the frame currently being recorded, snapshotted to
// the "last frame" counters at each present/flush so the debug overlay can
// report the previous frame's draw cost.
uint32_t s_frameDrawCalls = 0;
uint32_t s_frameVertices = 0;
uint32_t s_frameTriangles = 0;
uint32_t s_lastDrawCalls = 0;
uint32_t s_lastVertices = 0;
uint32_t s_lastTriangles = 0;

// Frames a vertex buffer stays out of locks before draws refer to it.
const uint32_t kStaticAfterFrames = 4;

GfxMatrix Identity()
{
    GfxMatrix m;
    memset(&m, 0, sizeof(m));
    m._11 = m._22 = m._33 = m._44 = 1.0f;
    return m;
}

void ResetState()
{
    s_state = GfxDrawState();
    s_clipDirty = true;
    s_state.world = s_state.view = s_state.projection = Identity();
    s_state.texture[0] = s_state.texture[1] = Identity();
    memset(s_state.lights, 0, sizeof(s_state.lights));
    memset(&s_state.material, 0, sizeof(s_state.material));
    s_state.stages[1].colorOp = GFX_TOP_DISABLE;
    s_state.stages[1].alphaOp = GFX_TOP_DISABLE;
    s_state.stages[1].texCoordIndex = 1;
    s_state.viewport.x = s_state.viewport.y = 0;
    s_state.viewport.width = s_width;
    s_state.viewport.height = s_height;
    s_state.viewport.minZ = 0.0f;
    s_state.viewport.maxZ = 1.0f;
    s_stateDirty = true;
}

inline void Touch()
{
    s_stateDirty = true;
}

uint32_t RecordState()
{
    if (s_stateDirty || s_frame.states.empty()) {
        s_frame.states.push_back(s_state);
        s_stateDirty = false;
    }
    return (uint32_t)s_frame.states.size() - 1;
}

// Vertices at a multiple of their size, so that the executor can draw them
// from their first vertex.
uint32_t AppendVertices(const void *data, size_t bytes, size_t stride)
{
    size_t offset = (s_frame.vertices.size() + stride - 1) / stride * stride;
    s_frame.vertices.resize(offset);
    s_frame.vertices.insert(s_frame.vertices.end(), (const uint8_t *)data, (const uint8_t *)data + bytes);
    return (uint32_t)offset;
}

// OPENCMR2_GFX_TRACE=file: one line per draw (primitive, counts, a hash of the
// vertices, indices and bound texture sizes, and the calling game function),
// "F n" per presented frame. Builds for different targets must write the same
// lines; diffing them finds drawing that differs (tools: addr2line on caller).
static FILE *TraceFile()
{
    static FILE *file = getenv("OPENCMR2_GFX_TRACE") ? fopen(getenv("OPENCMR2_GFX_TRACE"), "w") : NULL;
    return file;
}
static const void *s_traceCaller;
static unsigned s_traceFrame;

static uint32_t TraceHash(uint32_t h, const void *data, size_t size)
{
    const uint8_t *p = (const uint8_t *)data;
    for (size_t i = 0; i < size; i++)
        h = (h ^ p[i]) * 16777619u;
    return h;
}

// OpenCMR2 Gfx_SetOffscreenCull: drop a 3D triangle draw the GPU would clip entirely. The test is on
// the axis-aligned box of the vertices the draw covers (firstVertex..+vertexCount): the box's eight
// corners in clip space (row vectors: p * world * view * projection, as the vertex shader) all on the
// outer side of one plane of the clip volume means every triangle is too. The planes are moved out by
// 8 pixels of the viewport (the shader adds a half-pixel offset, x and y only, and TAA jitter only on the
// back buffer), the depth planes by a rounding margin; the near plane is taken at z = -w, outside the
// clip volume of both depth conventions (z >= 0 for Metal, z >= -w for OpenGL without clip control).
bool s_offscreenCull = false;
DWORD s_culledDraws = 0;
struct VertexBox { float lo[3], hi[3]; };
// Boxes of static vertex buffer ranges, per buffer and its version (a lock bumps it; Destroy drops it).
struct BufferBoxes { uint32_t version = 0; std::unordered_map<uint64_t, VertexBox> ranges; };
std::unordered_map<const GfxVertexBuffer *, BufferBoxes> s_bufferBoxes;

VertexBox BoxOf(const GfxVertex *v, DWORD count)
{
    VertexBox b = { { v[0].x, v[0].y, v[0].z }, { v[0].x, v[0].y, v[0].z } };
    for (DWORD i = 1; i < count; i++) {
        b.lo[0] = std::min(b.lo[0], v[i].x); b.hi[0] = std::max(b.hi[0], v[i].x);
        b.lo[1] = std::min(b.lo[1], v[i].y); b.hi[1] = std::max(b.hi[1], v[i].y);
        b.lo[2] = std::min(b.lo[2], v[i].z); b.hi[2] = std::max(b.hi[2], v[i].z);
    }
    return b;
}

struct ClipPlane { float nx, ny, nz, d; };
ClipPlane s_clipPlanes[6];

void UpdateClipInputs()
{
    GfxMatrix wv;
    const float *w = &s_state.world._11, *view = &s_state.view._11, *p = &s_state.projection._11;
    float *o = &wv._11;
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++)
            o[r * 4 + c] = w[r * 4 + 0] * view[0 * 4 + c] + w[r * 4 + 1] * view[1 * 4 + c] + w[r * 4 + 2] * view[2 * 4 + c] + w[r * 4 + 3] * view[3 * 4 + c];
    const float *a = &wv._11;
    o = &s_clipMatrix._11;
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++)
            o[r * 4 + c] = a[r * 4 + 0] * p[0 * 4 + c] + a[r * 4 + 1] * p[1 * 4 + c] + a[r * 4 + 2] * p[2 * 4 + c] + a[r * 4 + 3] * p[3 * 4 + c];
    s_clipKx = 1.0f + 8.0f / (float)std::max<DWORD>(1, s_state.viewport.width);
    s_clipKy = 1.0f + 8.0f / (float)std::max<DWORD>(1, s_state.viewport.height);
    const float *q = &s_clipMatrix._11, kx = s_clipKx, ky = s_clipKy;
    const float eps = 0.01f, zFar = 1.0f + 1e-4f;
    s_clipPlanes[0] = {  q[0] - kx * q[3],    q[4] - kx * q[7],    q[8] - kx * q[11],    q[12] - kx * q[15] - eps };
    s_clipPlanes[1] = { -q[0] - kx * q[3],   -q[4] - kx * q[7],   -q[8] - kx * q[11],   -q[12] - kx * q[15] - eps };
    s_clipPlanes[2] = {  q[1] - ky * q[3],    q[5] - ky * q[7],    q[9] - ky * q[11],    q[13] - ky * q[15] - eps };
    s_clipPlanes[3] = { -q[1] - ky * q[3],   -q[5] - ky * q[7],   -q[9] - ky * q[11],   -q[13] - ky * q[15] - eps };
    s_clipPlanes[4] = { -q[2] - q[3],        -q[6] - q[7],        -q[10] - q[11],       -q[14] - q[15] - eps };
    s_clipPlanes[5] = {  q[2] - zFar * q[3],  q[6] - zFar * q[7],  q[10] - zFar * q[11], q[14] - zFar * q[15] - eps };
    s_clipDirty = false;
}

bool BoxOutsideClip(const VertexBox &b)
{
    if (s_clipDirty)
        UpdateClipInputs();
    // An AABB is wholly outside a half-space iff the corner minimizing the plane normal is outside.
    for (int i = 0; i < 6; i++) {
        const ClipPlane &pl = s_clipPlanes[i];
        const float x = pl.nx > 0.0f ? b.lo[0] : b.hi[0];
        const float y = pl.ny > 0.0f ? b.lo[1] : b.hi[1];
        const float z = pl.nz > 0.0f ? b.lo[2] : b.hi[2];
        if (x * pl.nx + y * pl.ny + z * pl.nz + pl.d > 0.0f)
            return true;
    }
    return false;
}

// True when the draw would put no fragment on the target (see above).
bool CulledOffscreen(int primitive, const GfxVertex *vertices, DWORD vertexCount, const WORD *indices,
                     DWORD indexCount, GfxVertexBuffer *buffer, DWORD firstVertex, bool byReference, const VertexBox *knownBox)
{
    if (primitive != GFX_TRIANGLELIST && primitive != GFX_TRIANGLESTRIP && primitive != GFX_TRIANGLEFAN)
        return false;
    if (indices != NULL)
        for (DWORD i = 0; i < indexCount; i++)
            if (indices[i] >= vertexCount)
                return false;
    VertexBox box;
    if (knownBox != NULL)
        box = *knownBox;
    else if (byReference) {
        BufferBoxes &boxes = s_bufferBoxes[buffer];
        if (boxes.version != buffer->version) {
            boxes.ranges.clear();
            boxes.version = buffer->version;
        }
        const uint64_t key = ((uint64_t)firstVertex << 32) | vertexCount;
        auto found = boxes.ranges.find(key);
        if (found == boxes.ranges.end())
            found = boxes.ranges.emplace(key, BoxOf(vertices, vertexCount)).first;
        box = found->second;
    } else
        box = BoxOf(vertices, vertexCount);
    if (s_state.wind.height > 0.0f) {   // the shader leans it this far to one side
        box.lo[0] += std::min(0.0f, s_state.wind.offset);
        box.hi[0] += std::max(0.0f, s_state.wind.offset);
    }
    return BoxOutsideClip(box);
}

// Records a draw; fans become lists (SDL_GPU has no fans). With a buffer,
// the vertices are firstVertex.. of that buffer.
void RecordDraw(int primitive, bool transformed, const void *vertices, DWORD vertexCount, const WORD *indices,
                DWORD indexCount, GfxVertexBuffer *buffer = NULL, DWORD firstVertex = 0, const VertexBox *knownBox = NULL)
{
    if (FILE *trace = TraceFile()) {
        uint32_t h = TraceHash(2166136261u, vertices, vertexCount * (transformed ? sizeof(GfxTLVertex) : sizeof(GfxVertex)));
        if (indices != NULL)
            h = TraceHash(h, indices, indexCount * sizeof(WORD));
        for (int k = 0; k < 2; k++) {
            const GfxTexture *t = s_state.stages[k].texture;
            int size[2] = {t ? t->width : 0, t ? t->height : 0};
            h = TraceHash(h, size, sizeof(size));
        }
        fprintf(trace, "%d %d %u %u %08x %p\n", primitive, transformed ? 1 : 0, (unsigned)vertexCount,
                (unsigned)indexCount, h, s_traceCaller);
        static int dumpFrame = getenv("OPENCMR2_GFX_TRACE_FRAME") ? atoi(getenv("OPENCMR2_GFX_TRACE_FRAME")) : -1;
        if ((int)s_traceFrame == dumpFrame && transformed)
            for (DWORD v = 0; v < vertexCount; v++) {
                const GfxTLVertex *t = (const GfxTLVertex *)vertices + v;
                fprintf(trace, "  v %g %g %g %g c=%08x s=%08x uv=%g,%g tex=%dx%d\n", t->sx, t->sy, t->sz, t->rhw, t->color, t->specular, t->tu, t->tv,
                        s_state.stages[0].texture ? s_state.stages[0].texture->width : 0, s_state.stages[0].texture ? s_state.stages[0].texture->height : 0);
            }
    }
    if (vertexCount == 0 || s_executor == NULL)
        return;
    // Drawn by reference: a buffer unlocked for kStaticAfterFrames (its GPU copy is of this version).
    const bool byReference = buffer != NULL && s_presentedFrames - buffer->lastLockFrame >= kStaticAfterFrames;
    if (s_offscreenCull && !transformed &&
        CulledOffscreen(primitive, (const GfxVertex *)vertices, vertexCount, indices, indexCount, buffer, firstVertex, byReference, knownBox)) {
        s_culledDraws++;
        return;
    }
    std::vector<uint16_t> fan;
    if (primitive == GFX_TRIANGLEFAN) {
        DWORD n = indices ? indexCount : vertexCount;
        for (DWORD i = 1; i + 1 < n; i++) {
            fan.push_back(indices ? indices[0] : 0);
            fan.push_back(indices ? indices[i] : (uint16_t)i);
            fan.push_back(indices ? indices[i + 1] : (uint16_t)(i + 1));
        }
        primitive = GFX_TRIANGLELIST;
        indices = fan.data();
        indexCount = (DWORD)fan.size();
        if (indexCount == 0)
            return;
    }

    GfxCommand cmd = {};
    cmd.type = GFX_CMD_DRAW;
    cmd.primitive = primitive;
    cmd.transformed = transformed;
    cmd.vertexCount = vertexCount;
    if (byReference) {
        cmd.buffer = buffer;
        cmd.firstVertexByte = firstVertex * (uint32_t)sizeof(GfxVertex);
        if (buffer->referencedRecord != s_record) {
            buffer->referencedRecord = s_record;
            s_frame.buffers.push_back(buffer);
        }
    } else {
        size_t stride = transformed ? sizeof(GfxTLVertex) : sizeof(GfxVertex);
        cmd.firstVertexByte = AppendVertices(vertices, vertexCount * stride, stride);
    }
    if (indices != NULL) {
        cmd.firstIndex = (uint32_t)s_frame.indices.size();
        cmd.indexCount = indexCount;
        s_frame.indices.insert(s_frame.indices.end(), indices, indices + indexCount);
    } else {
        cmd.firstIndex = ~0u;
        cmd.indexCount = 0;
    }
    cmd.state = RecordState();
    // OpenCMR2: frame statistics for the debug overlay (previous frame at
    // draw time, snapshotted at present/flush).
    s_frameDrawCalls++;
    s_frameVertices += vertexCount;
    s_frameTriangles += (indices ? indexCount : vertexCount) / 3;
    s_frame.commands.push_back(cmd);
}

GfxStageState *Stage(int stage)
{
    return stage >= 0 && stage < 2 ? &s_state.stages[stage] : NULL;
}

GfxTexture *Root(GfxTexture *t)
{
    return t != NULL && t->cube != NULL ? t->cube : t;
}

// The desktop size, landscape: the game always runs that way (on Android the
// display can still report its natural portrait size).
void LandscapeDesktopSize(int *width, int *height)
{
    Sys_GetDesktopSize(width, height);
    if (*height > *width)
        std::swap(*width, *height);
}

// Resolutions at the display's aspect ratio, from 540 lines up to the display
// itself, and the original 4:3 ones up to 1024x768. At most 10 (the game's
// list), smallest first.
void BuildModes()
{
    static const int classic[][2] = { { 640, 480 }, { 800, 600 }, { 1024, 768 } };
    static const int heights[] = { 540, 720, 900, 1080, 1440, 2160 };
    int desktopW, desktopH;

    s_modes.clear();
    LandscapeDesktopSize(&desktopW, &desktopH);
    auto add = [&](int w, int h) {
        if (w <= desktopW && h <= desktopH &&
            std::find(s_modes.begin(), s_modes.end(), std::make_pair(w, h)) == s_modes.end())
            s_modes.push_back({ w, h });
    };
    for (const auto &c : classic)
        add(c[0], c[1]);
    for (int h : heights)
        add((int)((long long)h * desktopW / desktopH) & ~1, h);
    add(desktopW, desktopH);
    std::sort(s_modes.begin(), s_modes.end());
    while (s_modes.size() > 10)
        s_modes.erase(s_modes.begin() + 1);
}

} // namespace

// ---- formats -------------------------------------------------------------------------

int Gfx_BytesPerPixel(int format)
{
    switch (format) {
    case GFX_FORMAT_BGRX8:
    case GFX_FORMAT_BGRA8:
        return 4;
    case GFX_FORMAT_BUMP_DUDVL:
        return 3;
    default:
        return 0;
    }
}

size_t Gfx_LevelSize(int format, int width, int height, LONG *pitch)
{
    if (format == GFX_FORMAT_BC1 || format == GFX_FORMAT_BC3) {
        int blockBytes = format == GFX_FORMAT_BC1 ? 8 : 16;
        int bw = (width + 3) / 4, bh = (height + 3) / 4;
        if (pitch)
            *pitch = bw * blockBytes;
        return (size_t)bw * bh * blockBytes;
    }
    int bpp = Gfx_BytesPerPixel(format);
    if (pitch)
        *pitch = width * bpp;
    return (size_t)width * height * bpp;
}

extern "C" void Gfx_GetPixelFormat(int format, GfxPixelFormat *out)
{
    memset(out, 0, sizeof(*out));
    switch (format) {
    case GFX_FORMAT_BGRX8:
        out->flags = GFX_PF_RGB;
        out->bitsPerPixel = 32;
        out->redMask = 0x00ff0000;
        out->greenMask = 0x0000ff00;
        out->blueMask = 0x000000ff;
        break;
    case GFX_FORMAT_BGRA8:
        out->flags = GFX_PF_RGB | GFX_PF_ALPHA;
        out->bitsPerPixel = 32;
        out->redMask = 0x00ff0000;
        out->greenMask = 0x0000ff00;
        out->blueMask = 0x000000ff;
        out->alphaMask = 0xff000000;
        break;
    case GFX_FORMAT_BC1:
        out->flags = GFX_PF_FOURCC;
        out->fourCC = MAKEFOURCC('D', 'X', 'T', '1');
        break;
    case GFX_FORMAT_BC3:
        out->flags = GFX_PF_FOURCC;
        out->fourCC = MAKEFOURCC('D', 'X', 'T', '5');
        break;
    case GFX_FORMAT_BUMP_DUDVL:
        out->flags = GFX_PF_BUMP;
        out->bitsPerPixel = 24;
        out->redMask = 0x0000ff;
        out->greenMask = 0x00ff00;
        out->blueMask = 0xff0000;
        break;
    }
}

// ---- renderer choice -------------------------------------------------------------------

namespace {

enum Backend { BACKEND_NONE, BACKEND_NULL, BACKEND_GPU, BACKEND_GL };

// SDL_GPU (Vulkan, Direct3D 12, Metal) where the system has a hardware
// device for it, otherwise OpenGL 3.3, for GPUs older than Vulkan; [video] graphics_api
// (auto, sdl_gpu, opengl) chooses one. Decided once, before the window is
// made: OpenGL needs its window to be made for it.
Backend ChooseBackend()
{
    static Backend backend = BACKEND_NONE;
    if (backend != BACKEND_NONE)
        return backend;
    const char *headless = SDL_getenv("OPENCMR2_HEADLESS");
    if ((headless != NULL && *headless != '0') || Platform_GetSettingInt("video.headless", 0))
        return backend = BACKEND_NULL;
    const char *wanted = Platform_GetSetting("video.graphics_api", "auto");
#ifdef OPENCMR2_RENDERER_GL
    if (SDL_strcasecmp(wanted, "opengl") == 0)
        backend = BACKEND_GL;
    else if (SDL_strcasecmp(wanted, "sdl_gpu") == 0)
        backend = BACKEND_GPU;
    else if (Gfx_GpuIsAvailable())
        backend = BACKEND_GPU;
    else {
        Sys_Log("gfx: no hardware Vulkan, Direct3D 12 or Metal device for SDL_GPU: OpenGL 3.3");
        backend = BACKEND_GL;
    }
#else
    if (SDL_strcasecmp(wanted, "opengl") == 0)
        Sys_Log("gfx: this build has no OpenGL renderer");
    backend = BACKEND_GPU;
#endif
    return backend;
}

} // namespace

extern "C" unsigned long long Gfx_PrepareWindow(void)
{
#ifdef OPENCMR2_RENDERER_GL
    if (ChooseBackend() == BACKEND_GL)
        return Gfx_PrepareGlWindow();
#endif
    return 0;
}

extern "C" const char *Gfx_GetRendererName(void)
{
    return ChooseBackend() == BACKEND_GL ? "OpenCMR2 OpenGL" : "OpenCMR2 SDL_GPU";
}

// ---- device and frame ----------------------------------------------------------------

extern "C" BOOL Gfx_SetVideoMode(int width, int height, BOOL fullscreen)
{
    if (s_executor == NULL) {
        switch (ChooseBackend()) {
        case BACKEND_NULL:
            s_executor = Gfx_CreateNullExecutor();
            break;
#ifdef OPENCMR2_RENDERER_GL
        case BACKEND_GL:
            s_executor = Gfx_CreateGlExecutor();
            break;
#endif
        default:
            s_executor = Gfx_CreateGpuExecutor();
            break;
        }
    }
    s_width = width;
    s_height = height;
    Gfx_SetEffectStatus(0,0,-1,-1);
    if (!s_executor->SetVideoMode(width, height, fullscreen != 0)) {
        Sys_Log("gfx: could not set %dx%d", width, height);
        return FALSE;
    }
    ResetState();
    const char *backend=ChooseBackend()==BACKEND_NULL ? "headless/null" :
        ChooseBackend()==BACKEND_GL ? "OpenGL" : "SDL_GPU";
    Sys_Log("options: renderer initialized=%s, render=%dx%d, fullscreen=%d",backend,width,height,fullscreen!=0);
    return TRUE;
}

extern "C" void Gfx_SetFullscreen(BOOL fullscreen)
{
    if (s_executor != NULL)
        s_executor->SetFullscreen(fullscreen != 0);
}

extern "C" void Gfx_SetAnisotropy(int level)
{
    if (s_executor != NULL)
        s_executor->SetAnisotropy(level);
}

extern "C" void Gfx_SetMotionBlur(BOOL enabled, int mix)
{
    if (s_executor != NULL)
        s_executor->SetMotionBlur(enabled != 0, MotionBlurClampMix(mix));
}

extern "C" void Gfx_SetBloom(BOOL enabled, int intensity)
{
    if (s_executor != NULL)
        s_executor->SetBloom(enabled != 0, intensity);
}

static std::vector<GfxDustLobe> s_pendingDust;
static bool DustVolumeStateSupported()
{
    if (!s_executor || s_target || !s_executor->SupportsDustVolume()) return false;
    const int screenW=s_state.screenW>0?s_state.screenW:s_width;
    const int screenH=s_state.screenH>0?s_state.screenH:s_height;
    if(s_state.viewport.x || s_state.viewport.y || s_state.viewport.width!=(DWORD)screenW ||
       s_state.viewport.height!=(DWORD)screenH || s_state.projection._34==0)return false;
    float inverse[16];GfxMatrix vp;
    for(int r=0;r<4;r++)for(int c=0;c<4;c++){(&vp._11)[r*4+c]=0;for(int k=0;k<4;k++)(&vp._11)[r*4+c]+=(&s_state.view._11)[r*4+k]*(&s_state.projection._11)[k*4+c];}
    return DustVolume_Inverse(vp,inverse)&&DustVolume_Inverse(s_state.view,inverse);
}
extern "C" void Gfx_SetBodyDirt(float amount,float red,float green,float blue){
 s_state.bodyDirt[0]=std::clamp(amount,0.f,1.f);s_state.bodyDirt[1]=red;s_state.bodyDirt[2]=green;s_state.bodyDirt[3]=blue;Touch();
}
extern "C" void Gfx_SetObjectId(unsigned id){s_state.objectId=id;Touch();}
static unsigned s_playerObject=0;
extern "C" void Gfx_SetPlayerObject(unsigned id){s_playerObject=id;}
static BOOL s_playerInterior=FALSE;
extern "C" void Gfx_SetPlayerInterior(BOOL interior){s_playerInterior=interior;}
extern "C" void Gfx_GetBlendDepthState(int *out){
 if(!out)return;
 out[0]=s_state.depthTest;out[1]=s_state.depthWrite;out[2]=s_state.depthFunc;out[3]=s_state.alphaBlend;out[4]=s_state.srcBlend;out[5]=s_state.destBlend;
 out[6]=s_state.alphaTest;out[7]=(int)s_state.alphaRef;out[8]=s_state.fog;out[9]=s_state.lighting;
}
static bool s_raceWorld=false;
static float s_clouds[8]={};
extern "C" void Gfx_SetCloudEnvironment(float coverage,float base,float x,float y,float z){
 s_clouds[0]=coverage;s_clouds[1]=base;s_clouds[2]=x;s_clouds[3]=y;s_clouds[4]=z;
}
// The game drops s_raceWorld again as soon as a view's world is drawn; this one lasts until the frame is shown.
static bool s_frameHasRaceWorld=false;
extern "C" void Gfx_SetRaceWorld(BOOL enabled) { s_raceWorld=enabled!=0; if(s_raceWorld) s_frameHasRaceWorld=true; }
static int s_gradeArgs[4]={0,0,100,100};   // last Gfx_SetColorGrading args; world-end markers snapshot them
extern "C" void Gfx_EndWorldEffects(void)
{
    if (!s_target) { GfxCommand c={}; c.type=GFX_CMD_WORLD_END; c.raceWorld=s_raceWorld; c.playerObject=s_playerObject; c.interiorView=s_playerInterior!=0; c.state=RecordState(); memcpy(c.clouds,s_clouds,sizeof(c.clouds)); memcpy(c.grade,s_gradeArgs,sizeof(c.grade)); c.clouds[5]=Sys_GetTicksPrecise()/1000.f;
        if(s_raceWorld && s_executor){
            // Direction has no translation. Project against the actual race
            // view/projection, independent of the legacy flare/icon texture.
            const float *v=&s_state.view._11,*p=&s_state.projection._11;
            float eye[4]={},clip[4]={};
            for(int col=0;col<4;col++)for(int k=0;k<3;k++)eye[col]+=s_clouds[k+2]*v[k*4+col];
            for(int col=0;col<4;col++)for(int k=0;k<4;k++)clip[col]+=eye[k]*p[k*4+col];
            bool front=clip[3]>.0001f;float x=front?.5f+.5f*clip[0]/clip[3]:-1.f,y=front?.5f-.5f*clip[1]/clip[3]:-1.f;
            s_executor->SetSunScreenPosition(x,y,front&&x>=0&&x<=1&&y>=0&&y<=1);
        }
        s_frame.commands.push_back(c); }
}
static float s_dustSamplingCamera[6]={};
extern "C" void Gfx_NoteDustSamplingCamera(float x,float y,float z,float fx,float fy,float fz){s_dustSamplingCamera[0]=x;s_dustSamplingCamera[1]=y;s_dustSamplingCamera[2]=z;s_dustSamplingCamera[3]=fx;s_dustSamplingCamera[4]=fy;s_dustSamplingCamera[5]=fz;}
// Log-only diagnostics, at most once per second: does the camera the volume is encoded with match the camera the lobes
// were sampled for, and how close are the sampled lobes to the lens.
static void LogDustDiagnostics()
{
    static unsigned long long lastMs=0;
    const unsigned long long now=(unsigned long long)Sys_GetTicksPrecise();
    if(now-lastMs<1000ull&&lastMs!=0)return;
    lastMs=now;
    float inverseView[16];
    if(!DustVolume_Inverse(s_state.view,inverseView))return;
    const float *e=&inverseView[12];
    float dx=e[0]-s_dustSamplingCamera[0],dy=e[1]-s_dustSamplingCamera[1],dz=e[2]-s_dustSamplingCamera[2];
    // Forward direction of the encode view: world-space image of the +Z camera axis (third row of the inverse view).
    float efx=inverseView[8],efy=inverseView[9],efz=inverseView[10];
    float el=std::sqrt(efx*efx+efy*efy+efz*efz),sl=std::sqrt(s_dustSamplingCamera[3]*s_dustSamplingCamera[3]+s_dustSamplingCamera[4]*s_dustSamplingCamera[4]+s_dustSamplingCamera[5]*s_dustSamplingCamera[5]);
    float cosAngle=(el>0.f&&sl>0.f)?(efx*s_dustSamplingCamera[3]+efy*s_dustSamplingCamera[4]+efz*s_dustSamplingCamera[5])/(el*sl):0.f;
    int inside=0;float nearest=1e9f;
    for(const auto &l:s_pendingDust){
        float ex=e[0]-l.centreRadius[0],ey=e[1]-l.centreRadius[1],ez=e[2]-l.centreRadius[2];
        float d=std::sqrt(ex*ex+ey*ey+ez*ez);
        if(d<nearest)nearest=d;
        if(d<l.centreRadius[3])++inside;
    }
    Sys_Log("dust diag: lobes=%d camera(encode)=%.1f,%.1f,%.1f camera(sampling)=%.1f,%.1f,%.1f mismatch=%.2f forward_cos=%.4f (1 = same heading; sign convention unverified, projection not compared) nearest_lobe=%.2f lobes_containing_camera=%d",
        (int)s_pendingDust.size(),e[0],e[1],e[2],s_dustSamplingCamera[0],s_dustSamplingCamera[1],s_dustSamplingCamera[2],
        std::sqrt(dx*dx+dy*dy+dz*dz),cosAngle,nearest,inside);
}
extern "C" void Gfx_FlushDustVolume(void)
{
    if(s_pendingDust.empty())return;
    LogDustDiagnostics();
    if(!DustVolumeStateSupported()){
        Sys_Log("options: dust volume late-state rejected; check world pass viewport/projection");
        s_pendingDust.clear();return;
    }
    GfxCommand command={};command.type=GFX_CMD_DUST_VOLUME;
    command.dustCount=(int)s_pendingDust.size();command.state=RecordState();
    command.dustOffset=(unsigned)s_frame.dustLobes.size();
    s_frame.dustLobes.insert(s_frame.dustLobes.end(),s_pendingDust.begin(),s_pendingDust.end());
    s_frame.commands.push_back(command);s_pendingDust.clear();
}

extern "C" BOOL Gfx_DrawDustVolume(const GfxDustLobe *lobes,int count)
{
    if (!lobes || count<=0)return 0;
    if (!DustVolumeStateSupported()){
        static bool logged=false;
        if(!logged){Sys_Log("options: dust volume unavailable; wheel sheet fallback (viewport=%u,%u,%u,%u virtual=%dx%d render=%dx%d perspective=%d)",
            s_state.viewport.x,s_state.viewport.y,s_state.viewport.width,s_state.viewport.height,
            s_state.screenW,s_state.screenH,s_width,s_height,s_state.projection._34!=0);logged=true;}
        return 0;
    }
    // Particle collection happens before world drawing. Copy only the lobes;
    // camera/projection and command position belong to the completed world pass.
    s_pendingDust.assign(lobes,lobes+std::min(count,32));return 1;
}

extern "C" void Gfx_SetParticles(int type, int intensity)
{
    if (s_executor != NULL)
        s_executor->SetParticles(type, intensity);
}

extern "C" void Gfx_SetShadows(int type, int bias)
{
    if (s_executor != NULL)
        s_executor->SetShadows(type, bias);
}

extern "C" void Gfx_SetDepthOfField(BOOL enabled, int focalDistance, int focalRange, int maxBlur)
{
    if (s_executor != NULL)
        s_executor->SetDepthOfField(enabled != 0, focalDistance, focalRange, maxBlur);
}

extern "C" void Gfx_SetSpeedStreak(float strength)
{
    if (s_executor != NULL)
        s_executor->SetSpeedStreak(strength);
}

extern "C" void Gfx_SetVaporTrail(float strength)
{
    if (s_executor != NULL)
        s_executor->SetVaporTrail(strength);
}

static float s_tunnelNearClear=0;
extern "C" void Gfx_SetTunnelNearClear(float worldUnits){s_tunnelNearClear=worldUnits>0?worldUnits:0;}
extern "C" float Gfx_GetTunnelNearClear(void){return s_tunnelNearClear;}
extern "C" void Gfx_SetSpeedFocus(float speed)
{
    if (s_executor != NULL)
        s_executor->SetSpeedFocus(speed);
}

extern "C" void Gfx_SetTunnelFocus(float u, float v, int valid)
{
    if (s_executor != NULL)
        s_executor->SetTunnelFocus(u, v, valid);
}

extern "C" void Gfx_ClearVaporTrail(void)
{
    if (s_executor != NULL)
        s_executor->ClearVaporTrail();
}

extern "C" void Gfx_SetSpeedEffectsSuppressed(BOOL suppressed){if(s_executor)s_executor->SetSpeedEffectsSuppressed(suppressed!=0);}

extern "C" void Gfx_ClearSpeedEffects(void)
{
    if (s_executor != NULL)
        s_executor->ClearSpeedEffects();
}

extern "C" void Gfx_SetGodRays(BOOL enabled, int intensity)
{
    if (s_executor != NULL)
        s_executor->SetGodRays(enabled != 0, intensity);
}

extern "C" void Gfx_SetPostFog(BOOL enabled, int amount, int glow)
{
    if (s_executor != NULL)
        s_executor->SetPostFog(enabled != 0, amount, glow);
}

extern "C" void Gfx_SetPostFogClearDistance(int worldUnits)
{
    if (s_executor != NULL)
        s_executor->SetPostFogClearDistance(worldUnits);
}

extern "C" void Gfx_SetColorGrading(int temperature, int tint, int saturation, int contrast)
{
    s_gradeArgs[0]=temperature;s_gradeArgs[1]=tint;s_gradeArgs[2]=saturation;s_gradeArgs[3]=contrast;
    if (s_executor != NULL)
        s_executor->SetColorGrading(temperature, tint, saturation, contrast);
}

extern "C" void Gfx_Shutdown(void)
{
    while (!s_textures.empty())
        Gfx_DestroyTexture(s_textures.back());
    delete s_executor;
    s_executor = NULL;
}

extern "C" int Gfx_GetDisplayModeCount(void)
{
    if (s_modes.empty())
        BuildModes();
    return (int)s_modes.size();
}

extern "C" void Gfx_GetDefaultDisplayMode(int *width, int *height)
{
    // The display's own resolution: the menus, the HUD and the text are
    // scaled to the screen's height, so they stay the same size at any mode,
    // and the 3D picture is as sharp as the display.
    LandscapeDesktopSize(width, height);
}

extern "C" void Gfx_GetDisplayMode(int index, int *width, int *height)
{
    if (s_modes.empty())
        BuildModes();
    *width = s_modes[index].first;
    *height = s_modes[index].second;
}

extern "C" void Gfx_BeginScene(void)
{
}

extern "C" void Gfx_EndScene(void)
{
}

// OpenCMR2 diagnostics: wall-clock ms inside the frame executor (where the recorded frame is encoded and submitted) and, of that, the wait for
// the swapchain image, summed since launch. Measurement only; two clock reads per frame.
static double s_execTotalMs=0,s_waitTotalMs=0;static unsigned long long s_presentCount=0;
extern "C" unsigned long long Gfx_GetPresentCount(void){return s_presentCount;}
extern "C" void Gfx_NoteSwapchainWait(double ms){s_waitTotalMs+=ms;}
extern "C" void Gfx_GetPresentTimeTotals(double *execMs,double *waitMs){if(execMs)*execMs=s_execTotalMs;if(waitMs)*waitMs=s_waitTotalMs;}
static void Present(BOOL vsync, bool stretch)
{
    s_presentCount++;
    Input_SetTouchPicture(s_width, s_height, stretch);
    // Touch pads ride this frame's command stream, recorded last so they
    // draw on top, on frames that showed the race: menus skip the overlay.
    if (s_frameHasRaceWorld)
        TouchOverlay_RecordFrame(s_width, s_height, stretch);
    s_frameHasRaceWorld=false;
    s_raceWorld=false;
    s_pendingDust.clear(); // never leak an unflushed view into a later frame
    if (FILE *trace = TraceFile())
        fprintf(trace, "F %u\n", s_traceFrame++);
    if (Diagnostics::observer)
        Diagnostics::observer->BeginPresent();
    if (s_executor != NULL) {
        double t0 = Sys_GetTicksPrecise();
        s_executor->Execute(s_frame, s_textures, s_readback, true, vsync != 0, stretch);
        s_execTotalMs += Sys_GetTicksPrecise() - t0;
    }
    s_frame.Reset();
    // OpenCMR2: snapshot this frame's stats for the debug overlay, then reset.
    s_lastDrawCalls = s_frameDrawCalls;
    s_lastVertices = s_frameVertices;
    s_lastTriangles = s_frameTriangles;
    s_frameDrawCalls = 0;
    s_frameVertices = 0;
    s_frameTriangles = 0;
    s_record++;
    s_presentedFrames++;
    s_stateDirty = true;
    // A frame always starts on the back buffer.
    s_target = NULL;
    if (Diagnostics::observer)
        Diagnostics::observer->EndPresent();
}

extern "C" void Gfx_Present(BOOL vsync) { Present(vsync, false); }
extern "C" void Gfx_PresentStretched(BOOL vsync) { Present(vsync, true); }

// OpenCMR2: statistics of the frame last presented, for the debug overlay.
extern "C" uint32_t Gfx_GetFrameDrawCalls(void) { return s_lastDrawCalls; }
extern "C" uint32_t Gfx_GetRecordedDrawCalls(void) { return s_frameDrawCalls; }
extern "C" uint32_t Gfx_GetRecordedTriangles(void) { return s_frameTriangles; }
extern "C" void Gfx_SetOffscreenCull(BOOL on)
{
    s_offscreenCull = on != FALSE;
    if (!s_offscreenCull)
        s_clipDirty = true;  // no matrix compares in the normal, non-culling pass
}
extern "C" DWORD Gfx_GetCulledDraws(void) { return s_culledDraws; }

// Diagnostics for the memory overlay: every live texture is in s_textures, so
// the CPU total is the retained level copies and the GPU figure is the decoded
// 4 bytes/pixel the upload path writes (UploadSize: everything but native-BC
// expands to RGBA8; Metal decodes BC, so 4/px is exact there and an upper
// bound elsewhere). This is a logical color+depth size estimate for registered
// textures, including textures not uploaded yet, not measured GPU residency.
// Driver alignment, postprocess resources and transfer buffers are outside it.
// Threading: the gfx API is main-thread (Direct3D 7 model); tree wind workers
// only compute vertex data (SceneryPack.cpp ComputeAll), so s_textures cannot
// change while the overlay reads these counters.
extern "C" void Gfx_GetTextureMemoryStats(unsigned long long *cpuBytes, unsigned long long *gpuEstimateBytes,
                                          int *textureCount)
{
    unsigned long long cpu = 0, gpu = 0;
    for (GfxTexture *t : s_textures) {
        int faces = (t->flags & GFX_TEXTURE_CUBE) ? 6 : 1;
        for (int f = 0; f < faces; f++)
            for (int m = 0; m < t->mipLevels && m < 16; m++) {
                cpu += t->levels[f][m].size();
                int w = std::max(1, t->width >> m), h = std::max(1, t->height >> m);
                gpu += (unsigned long long)w * h * 4;
            }
        // GPU: D24S8 or D32F; GL: D24S8. Both allocate one 32-bit depth
        // attachment per render target, not per cube face (Ensure in each backend).
        if (t->flags & GFX_TEXTURE_RENDER_TARGET)
            gpu += (unsigned long long)t->width * t->height * 4;
    }
    if (cpuBytes)
        *cpuBytes = cpu;
    if (gpuEstimateBytes)
        *gpuEstimateBytes = gpu;
    if (textureCount)
        *textureCount = (int)s_textures.size();
}
extern "C" void Gfx_GetStreamBufferBytes(unsigned long long *vb, unsigned long long *ib, unsigned long long *upload)
{
    unsigned long long v = 0, i = 0, u = 0;
    if (s_executor != NULL)
        s_executor->GetStreamBufferBytes(&v, &i, &u);
    if (vb) *vb = v;
    if (ib) *ib = i;
    if (upload) *upload = u;
}
extern "C" uint32_t Gfx_GetFrameVertices(void) { return s_lastVertices; }
extern "C" uint32_t Gfx_GetFrameTriangles(void) { return s_lastTriangles; }

// Runs what is recorded so far without ending the frame.
static void Flush(void)
{
    if (s_executor != NULL)
        s_executor->Execute(s_frame, s_textures, s_readback, false, false);
    s_frame.Reset();
    // OpenCMR2: snapshot this frame's stats for the debug overlay, then reset.
    s_lastDrawCalls = s_frameDrawCalls;
    s_lastVertices = s_frameVertices;
    s_lastTriangles = s_frameTriangles;
    s_frameDrawCalls = 0;
    s_frameVertices = 0;
    s_frameTriangles = 0;
    s_record++;
    s_stateDirty = true;
    if (s_target != NULL)
        Gfx_SetRenderTarget(s_target);
}

extern "C" void Gfx_Clear(DWORD flags, DWORD color, float z)
{
    GfxCommand cmd = {};
    cmd.type = GFX_CMD_CLEAR;
    cmd.clearFlags = flags;
    cmd.clearColor = color;
    cmd.clearZ = z;
    cmd.clearViewport = s_state.viewport;
    cmd.clearScreenW = s_state.screenW;
    cmd.clearScreenH = s_state.screenH;
    s_frame.commands.push_back(cmd);
}

extern "C" void Gfx_SetViewport(const GfxViewport *viewport)
{
    if (s_state.viewport.width != viewport->width || s_state.viewport.height != viewport->height)
        s_clipDirty = true;
    s_state.viewport = *viewport;
    Touch();
}

extern "C" void Gfx_SetVirtualScreen(int width, int height)
{
    if (width <= 0 || height <= 0)
        width = height = 0;
    if (s_state.screenW == width && s_state.screenH == height)
        return;
    s_state.screenW = width;
    s_state.screenH = height;
    Touch();
}

extern "C" void Gfx_GetViewport(GfxViewport *viewport)
{
    *viewport = s_state.viewport;
}

extern "C" void Gfx_PushState(void)
{
    s_savedStates.push_back({s_state, s_target});
}

extern "C" void Gfx_PopState(void)
{
    if (s_savedStates.empty())
        return;
    const auto saved = s_savedStates.back();
    s_savedStates.pop_back();
    s_state = saved.first;
    s_clipDirty = true;
    Touch();
    if (s_target != saved.second)
        Gfx_SetRenderTarget(saved.second);
}

extern "C" void Gfx_SetRenderTarget(GfxTexture *target)
{
    GfxCommand cmd = {};
    cmd.type = GFX_CMD_TARGET;
    cmd.target = target;
    s_frame.commands.push_back(cmd);
    s_target = target;
    if (target != NULL)
        Root(target)->renderedTo = true;
}

extern "C" void Gfx_CaptureBackdrop(void)
{
    if (s_target != NULL)
        return;
    GfxCommand cmd = {};
    cmd.type = GFX_CMD_BACKDROP;
    s_frame.commands.push_back(cmd);
}

extern "C" void Gfx_SetDistanceFade(float start, float end)
{
    s_state.fadeStart = start;
    s_state.fadeEnd = end;
    Touch();
}

extern "C" void Gfx_SetWind(const GfxWind *wind)
{
    s_state.wind = wind != NULL && wind->height > 0.0f ? *wind : GfxWind{};
    Touch();
}

// ---- fixed-function state --------------------------------------------------------------

// Terrain and untransformed scenery frequently re-send the identity world
// matrix within a cube face. Exact representation keeps signed zeros and
// other float edge cases from changing the cache's notion of equal inputs.
static void SetClipTransform(GfxMatrix &current, const GfxMatrix &matrix)
{
    if (!s_clipDirty) {
        static_assert(sizeof(GfxMatrix) == 64, "compare all four 16-byte rows");
        const auto *a = reinterpret_cast<const unsigned char *>(&current);
        const auto *b = reinterpret_cast<const unsigned char *>(&matrix);
        if (memcmp(a + 48, b + 48, 16) == 0 && memcmp(a, b, 16) == 0 &&
            memcmp(a + 16, b + 16, 16) == 0 && memcmp(a + 32, b + 32, 16) == 0)
            return;
        s_clipDirty = true;
    }
    current = matrix;
}

extern "C" void Gfx_SetTransform(int type, const GfxMatrix *matrix)
{
    switch (type) {
    case GFX_TRANSFORM_WORLD: SetClipTransform(s_state.world, *matrix); break;
    case GFX_TRANSFORM_VIEW: SetClipTransform(s_state.view, *matrix); break;
    case GFX_TRANSFORM_PROJECTION: SetClipTransform(s_state.projection, *matrix); break;
    case GFX_TRANSFORM_TEXTURE0: s_state.texture[0] = *matrix; break;
    case GFX_TRANSFORM_TEXTURE1: s_state.texture[1] = *matrix; break;
    }
    Touch();
}

extern "C" void Gfx_GetTransform(int type, GfxMatrix *matrix)
{
    switch (type) {
    case GFX_TRANSFORM_WORLD: *matrix = s_state.world; break;
    case GFX_TRANSFORM_VIEW: *matrix = s_state.view; break;
    case GFX_TRANSFORM_PROJECTION: *matrix = s_state.projection; break;
    case GFX_TRANSFORM_TEXTURE0: *matrix = s_state.texture[0]; break;
    case GFX_TRANSFORM_TEXTURE1: *matrix = s_state.texture[1]; break;
    default: *matrix = Identity(); break;
    }
}

extern "C" void Gfx_SetLight(int index, const GfxLight *light)
{
    if (index >= 0 && index < 8) {
        s_state.lights[index] = *light;
        Touch();
    }
}

extern "C" void Gfx_EnableLight(int index, BOOL enable)
{
    if (index >= 0 && index < 8) {
        s_state.lightEnabled[index] = enable != 0;
        Touch();
    }
}

extern "C" void Gfx_SetMaterial(const GfxMaterial *material)
{
    s_state.material = *material;
    Touch();
}

#define SETTER(name, type, field)       \
    extern "C" void name(type value)    \
    {                                   \
        s_state.field = value;          \
        Touch();                        \
    }

SETTER(Gfx_SetAmbient, DWORD, ambient)
SETTER(Gfx_SetDiffuseMaterialSource, int, diffuseSource)
SETTER(Gfx_SetSpecularMaterialSource, int, specularSource)
SETTER(Gfx_SetAmbientMaterialSource, int, ambientSource)
SETTER(Gfx_SetEmissiveMaterialSource, int, emissiveSource)
SETTER(Gfx_SetFogColor, DWORD, fogColor)
SETTER(Gfx_SetFogVertexMode, int, fogVertexMode)
SETTER(Gfx_SetFogTableMode, int, fogTableMode)
SETTER(Gfx_SetFogStart, float, fogStart)
SETTER(Gfx_SetFogEnd, float, fogEnd)
SETTER(Gfx_SetDepthFunc, int, depthFunc)
SETTER(Gfx_SetCullMode, int, cull)
SETTER(Gfx_SetSrcBlend, int, srcBlend)
SETTER(Gfx_SetDestBlend, int, destBlend)
SETTER(Gfx_SetAlphaFunc, int, alphaFunc)
SETTER(Gfx_SetAlphaRef, DWORD, alphaRef)
SETTER(Gfx_SetTextureFactor, DWORD, textureFactor)

#define BOOL_SETTER(name, field)        \
    extern "C" void name(BOOL value)    \
    {                                   \
        s_state.field = value != 0;     \
        Touch();                        \
    }

BOOL_SETTER(Gfx_SetLighting, lighting)
BOOL_SETTER(Gfx_SetSpecular, specular)
BOOL_SETTER(Gfx_SetLocalViewer, localViewer)
BOOL_SETTER(Gfx_SetNormalizeNormals, normalizeNormals)
BOOL_SETTER(Gfx_SetColorVertex, colorVertex)
BOOL_SETTER(Gfx_SetFog, fog)
BOOL_SETTER(Gfx_SetDepthTest, depthTest)
BOOL_SETTER(Gfx_SetDepthWrite, depthWrite)
BOOL_SETTER(Gfx_SetAlphaBlend, alphaBlend)
BOOL_SETTER(Gfx_SetAlphaTest, alphaTest)

#define STAGE_SETTER(name, type, field)             \
    extern "C" void name(int stage, type value)     \
    {                                               \
        GfxStageState *s = Stage(stage);            \
        if (s != NULL) {                            \
            s->field = value;                       \
            Touch();                                \
        }                                           \
    }

STAGE_SETTER(Gfx_SetTexture, GfxTexture *, texture)
STAGE_SETTER(Gfx_SetStageColorOp, int, colorOp)
STAGE_SETTER(Gfx_SetStageColorArg1, int, colorArg1)
STAGE_SETTER(Gfx_SetStageColorArg2, int, colorArg2)
STAGE_SETTER(Gfx_SetStageAlphaOp, int, alphaOp)
STAGE_SETTER(Gfx_SetStageAlphaArg1, int, alphaArg1)
STAGE_SETTER(Gfx_SetStageAlphaArg2, int, alphaArg2)
STAGE_SETTER(Gfx_SetStageAddress, int, address)
STAGE_SETTER(Gfx_SetStageMinFilter, int, minFilter)
STAGE_SETTER(Gfx_SetStageMagFilter, int, magFilter)
STAGE_SETTER(Gfx_SetStageMipFilter, int, mipFilter)
STAGE_SETTER(Gfx_SetStageMaxMipLevel, int, maxMipLevel)
STAGE_SETTER(Gfx_SetStageTexCoordIndex, DWORD, texCoordIndex)
STAGE_SETTER(Gfx_SetStageTextureTransform, int, textureTransform)
STAGE_SETTER(Gfx_SetStageBumpEnvLScale, float, bumpLumScale)
STAGE_SETTER(Gfx_SetStageBumpEnvLOffset, float, bumpLumOffset)

extern "C" void Gfx_SetStageBumpEnvMat(int stage, int index, float value)
{
    GfxStageState *s = Stage(stage);
    if (s != NULL && index >= 0 && index < 4) {
        s->bumpMat[index] = value;
        Touch();
    }
}

// ---- geometry ----------------------------------------------------------------------

extern "C" GfxVertexBuffer *Gfx_CreateVertexBuffer(DWORD vertexCount)
{
    GfxVertexBuffer *buffer = new GfxVertexBuffer;
    buffer->vertices.resize(vertexCount);
    memset(buffer->vertices.data(), 0, vertexCount * sizeof(GfxVertex));
    return buffer;
}

extern "C" void Gfx_DestroyVertexBuffer(GfxVertexBuffer *buffer)
{
    if (buffer == NULL)
        return;
    // Draws recorded this frame may still use it.
    if (buffer->referencedRecord == s_record)
        Flush();
    if (s_executor != NULL)
        s_executor->DestroyVertexBuffer(buffer);
    s_bufferBoxes.erase(buffer);
    delete buffer;
}

extern "C" GfxVertex *Gfx_LockVertexBuffer(GfxVertexBuffer *buffer)
{
    if (buffer == NULL)
        return NULL;
    // Draws recorded this frame refer to the contents before this lock: run
    // them first. It is rare: buffers drawn by reference are rarely locked.
    if (buffer->referencedRecord == s_record)
        Flush();
    buffer->version++;
    buffer->lastLockFrame = s_presentedFrames;
    return buffer->vertices.data();
}

extern "C" const GfxVertex *Gfx_PeekVertexBuffer(GfxVertexBuffer *buffer, DWORD first, DWORD count)
{
    if (buffer == NULL || count == 0 || (size_t)first + count > buffer->vertices.size())
        return NULL;
    return buffer->vertices.data() + first;
}

extern "C" void Gfx_UnlockVertexBuffer(GfxVertexBuffer *)
{
}

extern "C" void Gfx_SetVertexBufferFinal(GfxVertexBuffer *buffer)
{
    if (buffer != NULL)
        buffer->lastLockFrame = s_presentedFrames - kStaticAfterFrames;   // a lock starts the wait again
}

extern "C" void Gfx_DrawPrimitiveVB(int primitive, GfxVertexBuffer *buffer, DWORD firstVertex, DWORD vertexCount)
{
    s_traceCaller = __builtin_return_address(0);
    if (buffer == NULL || firstVertex + vertexCount > buffer->vertices.size())
        return;
    RecordDraw(primitive, false, buffer->vertices.data() + firstVertex, vertexCount, NULL, 0, buffer, firstVertex);
}

extern "C" void Gfx_DrawIndexedPrimitiveVB(int primitive, GfxVertexBuffer *buffer, DWORD firstVertex, DWORD vertexCount,
                                           const WORD *indices, DWORD indexCount)
{
    s_traceCaller = __builtin_return_address(0);
    if (buffer == NULL || firstVertex + vertexCount > buffer->vertices.size())
        return;
    RecordDraw(primitive, false, buffer->vertices.data() + firstVertex, vertexCount, indices, indexCount, buffer,
               firstVertex);
}

extern "C" void Gfx_DrawPrimitive(int primitive, const GfxVertex *vertices, DWORD vertexCount)
{
    s_traceCaller = __builtin_return_address(0);
    RecordDraw(primitive, false, vertices, vertexCount, NULL, 0);
}

extern "C" void Gfx_DrawPrimitiveInBox(int primitive, const GfxVertex *vertices, DWORD vertexCount, const float *bounds)
{
    s_traceCaller = __builtin_return_address(0);
    VertexBox box = { { bounds[0], bounds[1], bounds[2] }, { bounds[3], bounds[4], bounds[5] } };
    RecordDraw(primitive, false, vertices, vertexCount, NULL, 0, NULL, 0, &box);
}

extern "C" void Gfx_DrawIndexedPrimitive(int primitive, const GfxVertex *vertices, DWORD vertexCount, const WORD *indices,
                                         DWORD indexCount)
{
    s_traceCaller = __builtin_return_address(0);
    RecordDraw(primitive, false, vertices, vertexCount, indices, indexCount);
}

extern "C" void Gfx_DrawPrimitiveTL(int primitive, const GfxTLVertex *vertices, DWORD vertexCount)
{
    s_traceCaller = __builtin_return_address(0);
    RecordDraw(primitive, true, vertices, vertexCount, NULL, 0);
}

extern "C" void Gfx_DrawIndexedPrimitiveTL(int primitive, const GfxTLVertex *vertices, DWORD vertexCount,
                                           const WORD *indices, DWORD indexCount)
{
    s_traceCaller = __builtin_return_address(0);
    RecordDraw(primitive, true, vertices, vertexCount, indices, indexCount);
}

// ---- textures -------------------------------------------------------------------------

extern "C" GfxTexture *Gfx_CreateTexture(int width, int height, int format, int mipLevels, DWORD flags)
{
    if (width <= 0 || height <= 0)
        return NULL;
    // Compressed and bump textures keep one level: the original's mip
    // generation (a DirectDraw stretch blit) only worked on plain RGB.
    if (format != GFX_FORMAT_BGRX8 && format != GFX_FORMAT_BGRA8)
        mipLevels = 1;
    if (flags & (GFX_TEXTURE_RENDER_TARGET | GFX_TEXTURE_CUBE))
        mipLevels = 1;
    if (mipLevels < 1)
        mipLevels = 1;
    if (mipLevels > 16)
        mipLevels = 16;

    GfxTexture *t = new GfxTexture();
    t->width = width;
    t->height = height;
    t->format = format;
    t->mipLevels = mipLevels;
    t->flags = flags;
    t->cube = NULL;
    t->face = 0;
    t->dirty = true;
    t->renderedTo = false;
    t->gpu = NULL;
    t->replacement = NULL;
    int faces = (flags & GFX_TEXTURE_CUBE) ? 6 : 1;
    for (int f = 0; f < faces; f++) {
        for (int m = 0; m < mipLevels; m++) {
            int w = std::max(1, width >> m), h = std::max(1, height >> m);
            t->levels[f][m].assign(Gfx_LevelSize(format, w, h, NULL), 0);
        }
    }
    for (int f = 0; f < 6; f++)
        t->faceViews[f] = NULL;
    if (flags & GFX_TEXTURE_CUBE) {
        t->faceViews[0] = t;
        for (int f = 1; f < 6; f++) {
            GfxTexture *v = new GfxTexture();
            v->width = width;
            v->height = height;
            v->format = format;
            v->mipLevels = 1;
            v->flags = flags;
            v->cube = t;
            v->face = f;
            v->gpu = NULL;
            t->faceViews[f] = v;
        }
    }
    s_textures.push_back(t);
    return t;
}

extern "C" void Gfx_DestroyTexture(GfxTexture *texture)
{
    if (texture == NULL || texture->cube != NULL)
        return;     // face views go with their cube
    for (int i = 0; i < 2; i++)
        if (Root(s_state.stages[i].texture) == texture)
            s_state.stages[i].texture = NULL;
    // Draws recorded this frame may still use it: flush them first.
    for (const GfxDrawState &state : s_frame.states)
        for (const GfxStageState &stage : state.stages)
            if (Root(stage.texture) == texture ||
                (Root(stage.texture) != NULL && Root(stage.texture)->replacement == texture)) {
                Flush();
                goto flushed;
            }
flushed:
    // Shutdown may visit a replacement before its owner. Detach it so the
    // owner cannot destroy it a second time (also applies to font fields).
    for (GfxTexture *owner : s_textures)
        if (owner->replacement == texture)
            owner->replacement = NULL;
    Gfx_DestroyTexture(texture->replacement);
    if (s_executor != NULL)
        s_executor->DestroyTexture(texture);
    s_textures.erase(std::remove(s_textures.begin(), s_textures.end(), texture), s_textures.end());
    for (int f = 1; f < 6; f++)
        delete texture->faceViews[f];
    delete texture;
}

extern "C" void Gfx_SetTextureReplacement(GfxTexture *texture, GfxTexture *replacement)
{
    texture = Root(texture);
    if (texture == NULL || texture->replacement == replacement)
        return;
    // Draws recorded so far read the previous one.
    Flush();
    Gfx_DestroyTexture(texture->replacement);
    texture->replacement = replacement;
}

extern "C" int Gfx_GetDistanceFieldScale(GfxTexture *texture)
{
    GfxTexture *drawn = Gfx_DrawnTexture(texture);
    if (drawn == NULL || !(drawn->flags & (GFX_TEXTURE_DISTANCE_FIELD | GFX_TEXTURE_VECTOR_ICON)) ||
        Root(texture)->width <= 0)
        return 0;
    return drawn->width / Root(texture)->width;
}

extern "C" void Gfx_VectorizeMenuDot(GfxTexture *texture)
{
    texture = Root(texture);
    if (texture == NULL || texture->replacement != NULL || texture->width != texture->height ||
        (texture->width != 16 && texture->width != 32))
        return;
    // Keep the original coverage for draws at native size and below. At
    // larger sizes the shader draws the same circle from its geometry.
    GfxTexture *dot = Gfx_CreateTexture(texture->width, texture->height, texture->format, 1,
                                       GFX_TEXTURE_MENU_DOT);
    if (dot == NULL)
        return;
    Gfx_CopyTexture(dot, texture);
    Gfx_SetTextureReplacement(texture, dot);
}

extern "C" float Gfx_GetSpriteTexelInset(GfxTexture *texture)
{
    GfxTexture *drawn = Gfx_DrawnTexture(texture);
    if (drawn != NULL && (drawn->flags & GFX_TEXTURE_MENU_DOT))
        return 0.0f;
    int field = Gfx_GetDistanceFieldScale(texture);
    return field > 0 ? 0.5f / field : 0.5f;
}

extern "C" int Gfx_TextureIsSeeThrough(GfxTexture *texture)
{
    texture = Gfx_DrawnTexture(texture);
    if (texture == NULL || texture->format != GFX_FORMAT_BGRA8)
        return 0;
    if (texture->seeThrough < 0) {
        const std::vector<uint8_t> &texels = texture->levels[0][0];
        size_t between = 0;
        for (size_t i = 3; i < texels.size(); i += 4)
            between += texels[i] > 0 && texels[i] < 250;
        texture->seeThrough = between * 10 >= texels.size() / 4 && between > 0 ? 1 : 0;
    }
    return texture->seeThrough;
}

extern "C" int Gfx_GetTextureMipCount(GfxTexture *texture)
{
    return texture != NULL ? Root(texture)->mipLevels : 0;
}

extern "C" GfxTexture *Gfx_GetCubeFace(GfxTexture *cube, int face)
{
    if (cube == NULL || face < 0 || face > 5)
        return NULL;
    cube = Root(cube);
    return cube->faceViews[face] != NULL ? cube->faceViews[face] : cube;
}

// The executor has uploaded the texture: its mip levels below the top are only
// read again if something locks one, which allocates it back. A game keeps
// hundreds of textures resident, so those levels are a quarter of their memory.
// Staging, render-target and cube textures keep every level: their CPU copy is
// what the game reads back or copies from.
void Gfx_TextureUploaded(GfxTexture *texture)
{
    if (texture == NULL || texture->cube != NULL || texture->mipLevels <= 1)
        return;
    if (texture->flags & (GFX_TEXTURE_STAGING | GFX_TEXTURE_RENDER_TARGET | GFX_TEXTURE_CUBE))
        return;
    for (int f = 0; f < 6; f++)
        for (int m = 1; m < texture->mipLevels; m++)
            std::vector<uint8_t>().swap(texture->levels[f][m]);
}

extern "C" BOOL Gfx_LockTexture(GfxTexture *texture, int face, int mip, GfxLockedRect *out)
{
    if (texture == NULL)
        return FALSE;
    if (texture->cube != NULL) {
        face = texture->face;
        texture = texture->cube;
    }
    if (mip < 0 || mip >= texture->mipLevels || face < 0 || face > 5)
        return FALSE;
    // A level freed after its upload comes back when something locks it.
    if (texture->levels[face][mip].empty())
        texture->levels[face][mip].assign(
            Gfx_LevelSize(texture->format, std::max(1, texture->width >> mip), std::max(1, texture->height >> mip), NULL), 0);
    if (texture->renderedTo && s_executor != NULL) {
        s_executor->ReadTexture(texture);
        texture->renderedTo = false;
    }
    int w = std::max(1, texture->width >> mip), h = std::max(1, texture->height >> mip);
    memset(out, 0, sizeof(*out));
    out->pixels = texture->levels[face][mip].data();
    Gfx_LevelSize(texture->format, w, h, &out->pitch);
    out->width = w;
    out->height = h;
    Gfx_GetPixelFormat(texture->format, &out->format);
    return TRUE;
}

extern "C" void Gfx_UnlockTexture(GfxTexture *texture, int, int)
{
    if (texture != NULL)
    {
        Root(texture)->dirty = true;
        Root(texture)->seeThrough = -1;
    }
}

namespace {

// The top level of a texture as BGRA pixels.
std::vector<uint32_t> ToBGRA(GfxTexture *t)
{
    std::vector<uint32_t> out((size_t)t->width * t->height);
    const uint8_t *src = t->levels[0][0].data();
    switch (t->format) {
    case GFX_FORMAT_BGRX8:
        for (size_t i = 0; i < out.size(); i++)
            out[i] = ((const uint32_t *)src)[i] | 0xff000000;
        break;
    case GFX_FORMAT_BGRA8:
        memcpy(out.data(), src, out.size() * 4);
        break;
    case GFX_FORMAT_BUMP_DUDVL:
        for (size_t i = 0; i < out.size(); i++)
            out[i] = src[i * 3] | src[i * 3 + 1] << 8 | src[i * 3 + 2] << 16 | 0xff000000;
        break;
    case GFX_FORMAT_BC1:
    case GFX_FORMAT_BC3: {
        int blockBytes = t->format == GFX_FORMAT_BC1 ? 8 : 16;
        int bw = (t->width + 3) / 4, bh = (t->height + 3) / 4;
        uint32_t block[16];
        for (int by = 0; by < bh; by++) {
            for (int bx = 0; bx < bw; bx++) {
                Gfx_DecodeBlock(t->format, src + (by * bw + bx) * blockBytes, block);
                for (int y = 0; y < 4; y++)
                    for (int x = 0; x < 4; x++) {
                        int px = bx * 4 + x, py = by * 4 + y;
                        if (px < t->width && py < t->height)
                            out[(size_t)py * t->width + px] = block[y * 4 + x];
                    }
            }
        }
        break;
    }
    }
    return out;
}

} // namespace

extern "C" void Gfx_CopyTexture(GfxTexture *dst, GfxTexture *src)
{
    dst = Root(dst);
    src = Root(src);
    if (dst == NULL || src == NULL)
        return;
    if (src->renderedTo && s_executor != NULL) {
        s_executor->ReadTexture(src);
        src->renderedTo = false;
    }
    if (dst->format == src->format && dst->width == src->width && dst->height == src->height) {
        dst->levels[0][0] = src->levels[0][0];
        dst->dirty = true;
        dst->seeThrough = -1;
        return;
    }
    if (dst->format == GFX_FORMAT_BC1 || dst->format == GFX_FORMAT_BC3) {
        Sys_Log("gfx: cannot convert a texture to a compressed format");
        return;
    }
    std::vector<uint32_t> pixels = ToBGRA(src);
    uint8_t *out = dst->levels[0][0].data();
    for (int y = 0; y < dst->height; y++) {
        int sy = y * src->height / dst->height;
        for (int x = 0; x < dst->width; x++) {
            int sx = x * src->width / dst->width;
            uint32_t p = pixels[(size_t)sy * src->width + sx];
            size_t i = (size_t)y * dst->width + x;
            if (dst->format == GFX_FORMAT_BUMP_DUDVL) {
                out[i * 3] = (uint8_t)p;
                out[i * 3 + 1] = (uint8_t)(p >> 8);
                out[i * 3 + 2] = (uint8_t)(p >> 16);
            } else {
                ((uint32_t *)out)[i] = p;
            }
        }
    }
    dst->dirty = true;
    dst->seeThrough = -1;
}

extern "C" void Gfx_GenerateMipmaps(GfxTexture *texture)
{
    texture = Root(texture);
    if (texture == NULL || (texture->format != GFX_FORMAT_BGRX8 && texture->format != GFX_FORMAT_BGRA8))
        return;
    for (int m = 1; m < texture->mipLevels; m++) {
        int sw = std::max(1, texture->width >> (m - 1)), sh = std::max(1, texture->height >> (m - 1));
        int dw = std::max(1, texture->width >> m), dh = std::max(1, texture->height >> m);
        const uint8_t *src = texture->levels[0][m - 1].data();
        uint8_t *dst = texture->levels[0][m].data();
        for (int y = 0; y < dh; y++) {
            for (int x = 0; x < dw; x++) {
                int sum[4] = { 0, 0, 0, 0 };
                for (int dy = 0; dy < 2; dy++)
                    for (int dx = 0; dx < 2; dx++) {
                        int sx = std::min(sw - 1, x * 2 + dx), sy = std::min(sh - 1, y * 2 + dy);
                        const uint8_t *p = src + ((size_t)sy * sw + sx) * 4;
                        for (int c = 0; c < 4; c++)
                            sum[c] += p[c];
                    }
                uint8_t *q = dst + ((size_t)y * dw + x) * 4;
                for (int c = 0; c < 4; c++)
                    q[c] = (uint8_t)((sum[c] + 2) / 4);
            }
        }
    }
    texture->dirty = true;
}

extern "C" void Gfx_SetReadBackWait(BOOL wait)
{
    s_readback.wait = wait != 0;
}

extern "C" BOOL Gfx_ReadBackBuffer(int x, int y, int width, int height, DWORD *pixels)
{
    if (s_executor != NULL)
        s_executor->CollectReadback(s_readback);
    s_readback.requested = true;
    s_readback.x = x;
    s_readback.y = y;
    s_readback.width = width;
    s_readback.height = height;
    if (!s_readback.ready || s_readback.readyWidth != width || s_readback.readyHeight != height)
        return FALSE;
    memcpy(pixels, s_readback.pixels.data(), (size_t)width * height * 4);
    return TRUE;
}

// ---- BC decoding -----------------------------------------------------------------------

namespace {

uint32_t Rgb565(uint16_t c)
{
    uint32_t r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
    r = (r << 3) | (r >> 2);
    g = (g << 2) | (g >> 4);
    b = (b << 3) | (b >> 2);
    return b | g << 8 | r << 16;
}

uint32_t Mix(uint32_t a, uint32_t b, int wa, int wb, int div)
{
    uint32_t out = 0;
    for (int s = 0; s < 24; s += 8) {
        uint32_t ca = (a >> s) & 0xff, cb = (b >> s) & 0xff;
        out |= ((ca * wa + cb * wb) / div) << s;
    }
    return out;
}

} // namespace

void Gfx_DecodeBlock(int format, const uint8_t *block, uint32_t out[16])
{
    const uint8_t *colour = format == GFX_FORMAT_BC3 ? block + 8 : block;
    uint16_t c0 = (uint16_t)(colour[0] | colour[1] << 8), c1 = (uint16_t)(colour[2] | colour[3] << 8);
    uint32_t palette[4];
    palette[0] = Rgb565(c0) | 0xff000000;
    palette[1] = Rgb565(c1) | 0xff000000;
    if (c0 > c1 || format == GFX_FORMAT_BC3) {
        palette[2] = Mix(palette[0], palette[1], 2, 1, 3) | 0xff000000;
        palette[3] = Mix(palette[0], palette[1], 1, 2, 3) | 0xff000000;
    } else {
        palette[2] = Mix(palette[0], palette[1], 1, 1, 2) | 0xff000000;
        palette[3] = 0;     // transparent black
    }
    uint32_t bits = colour[4] | colour[5] << 8 | colour[6] << 16 | (uint32_t)colour[7] << 24;
    for (int i = 0; i < 16; i++)
        out[i] = palette[(bits >> (i * 2)) & 3];

    if (format == GFX_FORMAT_BC3) {
        uint8_t a0 = block[0], a1 = block[1];
        uint8_t alphas[8];
        alphas[0] = a0;
        alphas[1] = a1;
        if (a0 > a1) {
            for (int i = 1; i < 7; i++)
                alphas[i + 1] = (uint8_t)(((7 - i) * a0 + i * a1) / 7);
        } else {
            for (int i = 1; i < 5; i++)
                alphas[i + 1] = (uint8_t)(((5 - i) * a0 + i * a1) / 5);
            alphas[6] = 0;
            alphas[7] = 255;
        }
        uint64_t abits = 0;
        for (int i = 0; i < 6; i++)
            abits |= (uint64_t)block[2 + i] << (8 * i);
        for (int i = 0; i < 16; i++)
            out[i] = (out[i] & 0x00ffffff) | (uint32_t)alphas[(abits >> (3 * i)) & 7] << 24;
    }
}

// ---- the null executor (headless runs) ---------------------------------------------------

namespace {

struct NullExecutor : GfxExecutor {
    bool SetVideoMode(int, int, bool) override { return true; }
    void SetFullscreen(bool) override {}
    void Execute(GfxFrame &, std::vector<GfxTexture *> &textures, GfxReadback &readback, bool present, bool,
                 bool) override
    {
        for (GfxTexture *t : textures) {
            t->dirty = false;
            Gfx_TextureUploaded(t);
        }
        if (present && readback.requested) {
            readback.pixels.assign((size_t)readback.width * readback.height, 0xff000000);
            readback.readyWidth = readback.width;
            readback.readyHeight = readback.height;
            readback.ready = true;
            readback.requested = false;
        }
    }
    void DestroyTexture(GfxTexture *) override {}
    void ReadTexture(GfxTexture *) override {}
};

} // namespace

GfxExecutor *Gfx_CreateNullExecutor(void)
{
    return new NullExecutor;
}

void Gfx_UseExecutor(GfxExecutor *executor)
{
    delete s_executor;
    s_executor = executor;
    ResetState();
}

// ---- shared by the executors -----------------------------------------------------------

void Gfx_SetWindowMode(SDL_Window *window, bool fullscreen, int width, int height)
{
    if (window == NULL)
        return;
    bool wasFullscreen = (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) != 0;
    SDL_SetWindowFullscreen(window, fullscreen);
    if (fullscreen)
        return;
    // Leaving fullscreen restores the earlier window size; the new size
    // only applies once the window is out of fullscreen.
    if (wasFullscreen)
        SDL_SyncWindow(window);
    int scale = Platform_GetSettingInt("video.window_scale", 1);
    if (scale < 1)
        scale = 1;
    SDL_SetWindowSize(window, width * scale, height * scale);
    SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
}

static char s_capturePath[1024];
static unsigned s_captureSerial;
extern "C" unsigned Gfx_GetCaptureSerial(void) { return s_captureSerial; }
extern "C" void Gfx_RequestCapture(const char *path)
{
    snprintf(s_capturePath, sizeof(s_capturePath), "%s", path ? path : "");
}

bool Gfx_CapturePending(void) { return s_capturePath[0] != 0; }
extern "C" BOOL Gfx_IsCapturePending(void) { return s_capturePath[0] != 0; }

bool Gfx_FrameHashWanted(void)
{
    return getenv("OPENCMR2_FRAME_HASH") != NULL || s_capturePath[0] != 0;
}

void Gfx_HashFrame(const uint8_t *bgra, int width, int height)
{
    static FILE *file = getenv("OPENCMR2_FRAME_HASH") ? fopen(getenv("OPENCMR2_FRAME_HASH"), "w") : NULL;
    static const char *dump = getenv("OPENCMR2_FRAME_DUMP");
    static int every = getenv("OPENCMR2_FRAME_DUMP_EVERY") ? atoi(getenv("OPENCMR2_FRAME_DUMP_EVERY")) : 600;
    static unsigned frame;
    if (s_capturePath[0]) {
        SDL_Surface *s = SDL_CreateSurfaceFrom(width, height, SDL_PIXELFORMAT_ARGB8888, (void *)bgra, width * 4);
        bool ok = s != NULL && SDL_SavePNG(s, s_capturePath);
        Sys_Log("capture: %s %s (%dx%d)", s_capturePath, ok ? "saved" : "FAILED", width, height);
        if (s != NULL)
            SDL_DestroySurface(s);
        s_capturePath[0] = 0;
        s_captureSerial++;
    }
    if (file == NULL)
        return;
    const size_t bytes = (size_t)width * height * 4;
    uint64_t h = 14695981039346656037ull;
    for (size_t i = 0; i < bytes; i++)
        h = (h ^ bgra[i]) * 1099511628211ull;
    fprintf(file, "%u %dx%d %016llx\n", frame, width, height, (unsigned long long)h);
    if (dump != NULL && every > 0 && frame % every == 0) {
        char path[1024];
        snprintf(path, sizeof(path), "%s/frame-%06u.bmp", dump, frame);
        SDL_Surface *s = SDL_CreateSurfaceFrom(width, height, SDL_PIXELFORMAT_ARGB8888, (void *)bgra, width * 4);
        if (s != NULL) {
            SDL_SaveBMP(s, path);
            SDL_DestroySurface(s);
        }
    }
    frame++;
}

extern "C" void Gfx_SetSunScreenPosition(float x,float y,BOOL visible) {
 if(s_executor)s_executor->SetSunScreenPosition(x,y,visible);
}
extern "C" void Gfx_SetFogCamera(float posX,float posZ,float fwdX,float fwdZ,float rightX,float rightZ,float invP11,float strength) {
 g_fogCamera=FogCamera{posX,posZ,fwdX,fwdZ,rightX,rightZ,invP11,strength};
}
extern "C" void Gfx_SetFogLights(const GfxFogLight *lights,int count) {
 if(s_executor)s_executor->SetFogLights(lights,count);
}
extern "C" void Gfx_SetShadowQuality(int resolution,int softness) {
 if(s_executor)s_executor->SetShadowQuality(resolution,softness);
}

static GfxEffectStatus effectStatus={0,0,-1,-1};
extern "C" void Gfx_SetEffectStatus(unsigned requested,unsigned encoded,int submitted,int metalFX){effectStatus={requested,encoded,submitted,metalFX};}
extern "C" GfxEffectStatus Gfx_GetEffectStatus(){return effectStatus;}

static GfxDofStatus dofStatus={0,0,0,0,0};
extern "C" void Gfx_SetDofStatus(GfxDofStatus status){dofStatus=status;}
extern "C" GfxDofStatus Gfx_GetDofStatus(void){return dofStatus;}
static GfxFogDepthStatus fogDepthStatus={};
extern "C" void Gfx_SetFogDepthStatus(GfxFogDepthStatus status){fogDepthStatus=status;}
extern "C" GfxFogDepthStatus Gfx_GetFogDepthStatus(void){return fogDepthStatus;}
static GfxFogProbeStatus fogProbeStatus={};
extern "C" void Gfx_SetFogProbeStatus(GfxFogProbeStatus status){fogProbeStatus=status;}
extern "C" GfxFogProbeStatus Gfx_GetFogProbeStatus(void){return fogProbeStatus;}

static int raysStatus=GFX_RAYS_UNKNOWN;
extern "C" void Gfx_SetRaysStatus(int reason){raysStatus=reason;}
extern "C" int Gfx_GetRaysStatus(void){return raysStatus;}
