#pragma once
// Made-up meshes and scene nodes for tests that link the game (opencmr2_platform).
#include "port/types.h"
#include "Graphics.h"
#include "Mesh.h"
#include "MeshVertex.h"
#include "SceneNode.h"
#include <initializer_list>
#include <vector>

struct GraphicsTestAccess {
    static Texture **Textures() { return CGraphics::GetTextureBuffer(); }
    static GfxVertexBuffer *Buffer(int index) { return CGraphics::m_pTextureManager->pVertexBuffers[index]; }   // of an uploaded mesh
    static void QuadBuffer(GfxVertexBuffer *b) { CGraphics::m_pTextureManager->pVertexBuffer1 = b; }             // what Quad2D_DrawLayer fills
};

struct Point { float x, y, z; };

// A mesh the way the loaders leave one: vertices, triangles, and a part (an index list) for each texture.
struct TestMesh {
    Mesh mesh = {};
    std::vector<MeshVertexF> vertices;
    std::vector<MeshTriangle> triangles;
    std::vector<MeshPart> parts;
    std::vector<std::vector<unsigned short>> indices;
    void Triangle(Point a, Point b, Point c, int texture, unsigned short flags = 0)
    {
        MeshTriangle t = {};
        t.flags = flags;
        for (int &x : t.textures) x = -1;
        t.textures[0] = texture;
        const Point points[3] = {a, b, c};
        for (int k = 0; k < 3; k++) {
            MeshVertexF v = {};
            v.x = points[k].x; v.y = points[k].y; v.z = points[k].z;
            v.diffuseColour = 0xffffffff;
            t.vertexIndex[k] = (unsigned short)vertices.size();
            vertices.push_back(v);
        }
        triangles.push_back(t);
    }
    void Quad(Point a, Point b, Point c, Point d, int texture, unsigned short flags = 0)
    {
        Triangle(a, b, c, texture, flags);
        Triangle(a, c, d, texture, flags);
    }
    void Finish()
    {
        mesh.pVertexData = (DWORD *)&vertices[0];
        mesh.field_0x10 = (int)vertices.size();
        mesh.pTriangles = &triangles[0];
        mesh.triangleCount = (int)triangles.size();
        mesh.flags = 0x20;   // keeps the lighting mode, like the shipped cockpits
        for (const MeshTriangle &t : triangles) {
            if (parts.empty() || parts.back().texture != t.textures[0]) {
                MeshPart p = {};
                p.texture = t.textures[0];
                p.maxIndex = mesh.field_0x10 - 1;
                parts.push_back(p);
                indices.push_back(std::vector<unsigned short>());
            }
            for (int k = 0; k < 3; k++) indices.back().push_back(t.vertexIndex[k]);
        }
        mesh.partCount = (int)parts.size();
        for (size_t i = 0; i < parts.size(); i++) {
            parts[i].pData = &indices[i][0];
            parts[i].indexCount = (int)indices[i].size();
            mesh.pParts[i] = &parts[i];
        }
        Mesh_UploadVertices(&mesh);
    }
};

static void Place(SceneNode &node, SceneNode *parent, unsigned flags, Mesh *mesh)
{
    for (FixMatrix *m : {&node.local, &node.current, &node.world}) m->right.x = m->up.y = m->forward.z = m->pw = 65536;
    for (int i = 0; i < 16; i += 5) node.worldF[i] = 1;
    node.pParent = parent;
    node.flags = flags;
    node.pObject = mesh;
    node.type = mesh ? SCENE_NODE_MESH : SCENE_NODE_EMPTY;
    node.viewMask = 1;
}
