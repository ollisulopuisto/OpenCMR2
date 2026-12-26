// Mesh_BuildParts (game/Mesh.cpp): a mesh has room for 50 parts, one per change of texture along its triangles. A mesh with more used
// to be written over what follows the list; smoother road bends did that, and the game crashed now and then at a stage's start.
#include "port/types.h"
#include "Mesh.h"
#include "Graphics.h"
#include "Frontend.h"
#include "FileBuffer.h"
#include "RoadCrestDraw.h"
#include "port/gfx.h"
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
void Mesh_BuildParts(Mesh *);
static int fails = 0;
#define CHECK(c) do{ if(!(c)){ std::printf("FAIL %d: %s\n", __LINE__, #c); ++fails; } }while(0)
static int logs = 0;
extern "C" void Sys_Log(const char *, ...) { ++logs; }
// What the rest of Mesh.cpp needs; nothing here calls it.
extern "C" GfxVertexBuffer *Gfx_CreateVertexBuffer(DWORD) { return nullptr; }
extern "C" GfxVertex *Gfx_LockVertexBuffer(GfxVertexBuffer *) { return nullptr; }
extern "C" void Gfx_UnlockVertexBuffer(GfxVertexBuffer *) {}
void RoadCrest_NoteMesh(const Mesh *) {}
void RoadCrest_ApplyMesh(const Mesh *, void *) {}
void *CFileBuffer::AllocateLockedBuffer(size_t size) { void *p = std::malloc(size ? size : 1); memset(p, 0xCD, size); return p; }
void CFileBuffer::FreeGenericFileBuffer(void *p) { std::free(p); }
double CGraphics::m_oneOver65536 = 1.0 / 65536.0;
double CGraphics::m_65536 = 65536.0;
D3DTextureManager *CGraphics::m_pTextureManager = nullptr;
void CGraphics::ReleaseVertexBuffers() {}
void CGraphics::AllocateSharedVertexBuffers() {}
void FixMatrix_GetRight(FixVector *, FixMatrix *) {}
void FixMatrix_GetUp(FixVector *, FixMatrix *) {}
void FixMatrix_GetForward(FixVector *, FixMatrix *) {}
void FixMatrix_GetPosition(FixVector *, FixMatrix *) {}
void FixMatrix_SetRight(FixVector *, FixMatrix *) {}
void FixMatrix_SetUp(FixVector *, FixMatrix *) {}
void FixMatrix_SetForward(FixVector *, FixMatrix *) {}
void FixMatrix_SetPosition(FixVector *, FixMatrix *) {}
int FixMatrix_InverseRotateVector(FixVector *, FixVector *, FixMatrix *) { return 0; }
unsigned short g_sqrtTable[4096];
char CFrontend::m_stringDest[MAX_PATH];
int g_sectorCount = 0;
Sector *g_sectors[14096];
int g_unk0x0067f228 = 0;
struct Held { Mesh mesh; unsigned char after[4096]; };
// All vertices are past the 999th, where the original stopped looking for a part's first.
// textures: of each triangle in turn. Returns the parts and checks that every drawn triangle is in one of its texture.
static int Build(const std::vector<int> &textures, int &drawn)
{
    static Held held; memset(&held, 0, sizeof held); memset(held.after, 0xAB, sizeof held.after);
    std::vector<MeshTriangle> t(textures.size()); memset(t.data(), 0, t.size() * sizeof t[0]);
    for (size_t i = 0; i < t.size(); i++) { t[i].textures[0] = textures[i]; for (int k = 0; k < 3; k++) t[i].vertexIndex[k] = (unsigned short)(1200 + i + k); }
    held.mesh.pTriangles = t.data(); held.mesh.triangleCount = (int)t.size(); held.mesh.lodCount = 0x5a;
    Mesh_BuildParts(&held.mesh);
    for (unsigned char c : held.after) CHECK(c == 0xAB);
    CHECK(held.mesh.lodCount == 0x5a && held.mesh.lodIndex == 0 && held.mesh.pCollisionRecords == nullptr);
    const int parts = held.mesh.partCount; CHECK(parts >= 0 && parts <= 50);
    int corners = 0, at = 0;
    for (int i = 0; i < parts && i < 50; i++) {
        const MeshPart *p = held.mesh.pParts[i]; corners += p->indexCount;
        for (int k = 0; k < p->indexCount; k += 3, at++) { CHECK(t[at].textures[0] == p->texture); CHECK(p->pData[k] + p->minIndex == t[at].vertexIndex[0]); }
    }
    drawn = corners / 3; CHECK(drawn == held.mesh.triangleCount);
    return parts;
}
int main()
{
    int drawn = 0;
    CHECK(Build({4, 4, 7, 7, 4}, drawn) == 3 && drawn == 5);                 // as the original: in order, a part per change
    std::vector<int> t; for (int i = 0; i < 50; i++) t.push_back(i % 2);
    CHECK(Build(t, drawn) == 50 && drawn == 50 && logs == 0);                // exactly full
    for (int i = 0; i < 250; i++) t.push_back(i % 9);
    CHECK(Build(t, drawn) == 9 && drawn == 300 && logs == 1);                // too many changes: by texture, nothing lost
    t.clear(); for (int i = 0; i < 240; i++) t.push_back(i % 60);
    CHECK(Build(t, drawn) == 50 && drawn == 200 && logs == 2);               // too many textures: the first 50 are drawn
    CHECK(Build({}, drawn) == 0 && drawn == 0);
    if (!fails) std::puts("mesh parts ok");
    return fails;
}
