// A stage with more vertices than the original 100 shared vertex buffers hold: every mesh gets its own slot
// with its own vertices. Before, the meshes that no longer fitted were drawn from buffer 0 (holes and stray
// ground on Finland 1 with rounded crests). Real upload, stage-free and release code; no window, no game data.
#include "port/types.h"
#include "port/gfx.h"
#include "Graphics.h"
#include "Mesh.h"
#include <cstdio>
#include <cstring>
#include <memory>
#include <set>
#include <vector>

extern void StageObject_FreeAll();

#define REQUIRE(x) do { if (!(x)) { fprintf(stderr, "shared vertex buffers: line %d: %s\n", __LINE__, #x); return 1; } } while (0)

struct GraphicsTestAccess {
    static void Use(D3DTextureManager *manager) { CGraphics::m_pTextureManager = manager; CGraphics::AllocateSharedVertexBuffers(); }
};

static DWORD Marker(int mesh, int vertex) { return 0xff000000u + (DWORD)(mesh * 2000 + vertex); }

int main()
{
    // Two meshes of 1200 do not fit in one buffer of 2000, so this needs 450 buffers. A stage's models hold up
    // to 200000 vertices, plus scenery, in partly filled buffers: 400 is the least the table must have.
    const int kMeshes = 450, kVertices = 1200;
    static D3DTextureManager manager;
    GraphicsTestAccess::Use(&manager);

    std::vector<GfxVertex> vertices(kVertices);
    std::vector<std::unique_ptr<Mesh>> meshes;
    for (int m = 0; m < kMeshes; m++) {
        meshes.push_back(std::unique_ptr<Mesh>(new Mesh()));
        Mesh *mesh = meshes.back().get();
        memset(&vertices[0], 0, vertices.size() * sizeof(GfxVertex));
        for (int v = 0; v < kVertices; v++) vertices[v].diffuse = Marker(m, v);
        mesh->pVertexData = (DWORD *)&vertices[0];
        mesh->field_0x10 = kVertices;
        mesh->vertexBufferIndex = -1;
        Mesh_UploadVertices(mesh);
    }
    std::set<int> used;
    for (int m = 0; m < kMeshes; m++) {
        const Mesh *mesh = meshes[m].get();
        REQUIRE(mesh->vertexBufferIndex >= 0 && mesh->vertexBufferIndex < SHARED_VERTEX_BUFFERS);
        REQUIRE(used.insert(mesh->vertexBufferIndex).second);
        const GfxVertex *drawn = Gfx_PeekVertexBuffer(manager.pVertexBuffers[mesh->vertexBufferIndex], (DWORD)mesh->vertexOffset, kVertices);
        REQUIRE(drawn != nullptr);
        for (int v = 0; v < kVertices; v++) REQUIRE(drawn[v].diffuse == Marker(m, v));
    }

    // Between stages every buffer is empty again, and the next stage starts at the first one.
    StageObject_FreeAll();
    for (int i = 0; i < SHARED_VERTEX_BUFFERS; i++) REQUIRE(manager.vertexBufferFill[i] == 0);
    Mesh_UploadVertices(meshes[kMeshes - 1].get());
    REQUIRE(meshes[kMeshes - 1]->vertexBufferIndex == 0 && meshes[kMeshes - 1]->vertexOffset == 0);

    CGraphics::ReleaseVertexBuffers();
    for (int i = 0; i < SHARED_VERTEX_BUFFERS; i++) REQUIRE(manager.pVertexBuffers[i] == nullptr && manager.vertexBufferFill[i] == 0);
    printf("shared vertex buffers: %d meshes in %d buffers, emptied and released\n", kMeshes, (int)used.size());
    return 0;
}
