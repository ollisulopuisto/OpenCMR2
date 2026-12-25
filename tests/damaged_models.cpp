// 3D models (C3D: cars, stages, scenery) whose tables, indices or links lie. The check the loader makes before it
// turns them into pointers, on a small model made here and on every way to damage it.
#include "damaged_file.h"
#include "Graphics.h"
#include "Mesh.h"
#include "SceneNode.h"
#include "Texture.h"

extern const char *Sector_FindModelFault(const BYTE *, size_t);
extern SceneNode *Sector_BuildC3DModelScene(void *, SceneNode *, GenericFile *);

static D3DTextureManager manager;
struct GraphicsTestAccess {
    static void Use()
    {
        static TextureFormat rgb = { GFX_FORMAT_BGRX8 };
        manager.textureInfo1 = &rgb;
        CGraphics::m_pTextureManager = &manager;
        CGraphics::AllocateSharedVertexBuffers();
    }
};

// Two nodes, one mesh of four vertices and two triangles, one collision record, one texture.
enum { kNode = 0x30, kMesh = kNode + 2 * 0x18c, kTriangle = kMesh + 0x120, kVertex = kTriangle + 2 * 0x4c,
       kLight = kVertex + 4 * 0x30, kRecord = kLight + 4 * 4, kTexture = kRecord + 0x5c, kName = kTexture + 0x18, kEnd = kName + 0x104 };

static Bytes Model()
{
    Bytes m(kEnd, 0);
    memcpy(&m[0], "PP_F", 4);
    Set32(m, 0x0c, kName);
    Set32(m, 0x14, 4);
    Set16(m, 0x18, 2);
    Set16(m, 0x1a, 1);
    Set32(m, 0x20, 2);
    Set16(m, 0x24, 1);
    Set16(m, 0x26, 1);
    for (int n = 0; n < 2; n++) {
        for (int link : { 0, 4, 8, 0xc, 0x170 }) Set32(m, kNode + n * 0x18c + link, 0xffffffffu);
        Set16(m, kNode + n * 0x18c + 0x24, 0xffff);
    }
    Set32(m, kNode + 4, 0x18c);         // the second node is the first's child
    Set32(m, kNode + 0x18c + 8, 0);
    Set32(m, kNode + 0x18c + 0xc, 0);   // and has the mesh
    Set32(m, kMesh + 0x10, 4);
    Set32(m, kMesh + 0x28, 2);
    m[kMesh + 0x113] = 1;
    Set32(m, kMesh + 0x10c, 0);
    for (int t = 0; t < 2; t++) {
        for (int k = 1; k < 10; k++) Set32(m, kTriangle + t * 0x4c + 4 + k * 4, 0xffffffffu);
        for (int v = 0; v < 3; v++) Set16(m, kTriangle + t * 0x4c + 0x40 + v * 2, (unsigned)(t + v));
    }
    Set32(m, kRecord + 0x58, 0xffffffffu);
    Set16(m, kTexture + 0xc, 1);
    memcpy(&m[kName], "C:\\PIC", 6);
    return m;
}

static std::string Fault(const Bytes &model)
{
    const Bytes copy = model;   // exactly as long as the model, for the sanitizers
    const char *fault = Sector_FindModelFault(copy.data(), copy.size());
    return fault != NULL ? fault : "";
}
static std::string With(size_t at, uint32_t value)
{
    Bytes model = Model();
    Set32(model, at, value);
    return Fault(model);
}

int main()
{
    DamagedFiles files;
    GraphicsTestAccess::Use();
    const Bytes good = Model();
    REQUIRE(Fault(good) == "");
    for (size_t n = 0; n < good.size(); n++) REQUIRE(Fault(Bytes(good.begin(), good.begin() + (long)n)) != "");

    REQUIRE(With(0x14, 0x7fffffff) == "tables" && With(0x20, 0xffffffffu) == "tables" && With(0x10, 0x80000000u) == "tables");
    REQUIRE(With(0x0c, 0x7ffffff0) == "texture names" && With(0x0c, 0xffffffffu) == "texture names");
    REQUIRE(With(kTexture + 0x14, 1) == "texture names" && With(kTexture + 0xc, 0xffff) == "texture list");
    REQUIRE(With(kName, 0x41414141) == "texture names");
    Bytes model = good;
    memset(&model[kName + 3], 'A', 0x104 - 3);     // a name that does not end; the longest was copied to 64 bytes
    REQUIRE(Fault(model) == "texture names");
    model[kName + 3 + 70] = 0;
    REQUIRE(Fault(model) == "texture names");
    model[kName + 3 + 50] = 0;
    REQUIRE(Fault(model) == "");
    REQUIRE(With(kTriangle + 4, 1) == "texture numbers" && With(kTriangle + 4 + 36, 0x7fffffff) == "texture numbers" && With(kTriangle + 4, (uint32_t)-2) == "texture numbers");
    REQUIRE(With(kTriangle + 0x40, 4) == "vertex numbers" && With(kTriangle + 0x4c + 0x40, 0xffff0000u) == "vertex numbers");
    REQUIRE(With(kMesh + 0x10, 5) == "vertices" && With(kMesh + 0xc, 1) == "vertices" && With(kMesh + 0xc, 0xffffffffu) == "vertices");
    REQUIRE(With(kMesh + 0x34, 4) == "light levels" && With(kMesh + 0x28, 3) == "triangles" && With(kMesh + 0x24, 0x4c) == "triangles");
    REQUIRE(With(kMesh + 0x100, 7) == "mesh state" && With(kMesh + 0x110, 0x01010000) == "mesh state" && With(kMesh + 0x110, 0) == "mesh without data");
    // Lists that run in a circle: a node that is its own child or next, its parent's parent, a collision box after itself.
    REQUIRE(With(kNode + 0x18c, 0x18c) == "node tree" && With(kNode + 0x18c + 4, 0) == "node tree" && With(kNode + 8, 0x18c) == "node tree");
    REQUIRE(With(kNode + 0x170, 0) == "node tree" && With(kRecord + 0x58, 0) == "collision list");

    // A mesh has room for fifty groups of triangles with the same texture.
    auto groups = [&](unsigned count) {
        Bytes many(good.begin(), good.begin() + kTriangle);
        for (unsigned t = 0; t < count; t++) {
            many.insert(many.end(), good.begin() + kTriangle, good.begin() + kTriangle + 0x4c);
            Set32(many, kTriangle + t * 0x4c + 4, t % 2 ? 0 : 0xffffffffu);
        }
        many.insert(many.end(), good.begin() + kVertex, good.end());
        Set32(many, 0x20, count);
        Set32(many, kMesh + 0x28, count);
        Set32(many, 0x0c, (uint32_t)(kName + (count - 2) * 0x4c));
        return Fault(many);
    };
    REQUIRE(groups(50) == "" && groups(51) == "too many material groups");

    // Any byte changed: it answers, within the file. (What gets through is loaded by the cases above.)
    uint32_t random = 7;
    int refused = 0;
    for (int i = 0; i < 40000; i++) {
        model = good;
        for (int k = 0; k < 1 + i % 3; k++) {
            random = random * 1664525 + 1013904223;
            model[(random >> 8) % model.size()] = (unsigned char)(random >> 3);
        }
        refused += Fault(model) != "";
    }
    REQUIRE(refused > 1000);

    // The intact one loads: its nodes, mesh and texture. (Its texture is a damaged one, which becomes a grey image.)
    GenericFile archive = files.Archive(ArchiveOf({ { "m.c3d", good }, { "pic.tga", Bytes(3, 0) } }));
    char name[] = "m.c3d";
    void *data = CGenericFileLoader::FindFile(&archive, name, NULL, NULL, 0);
    REQUIRE(data != NULL);
    SceneNode *root = Sector_BuildC3DModelScene(data, NULL, &archive);
    REQUIRE(root != NULL && root->pFirstChild != NULL && root->pFirstChild->pParent == root && root->pNext == NULL);
    Mesh *mesh = (Mesh *)root->pFirstChild->pObject;
    REQUIRE(mesh != NULL && mesh->partCount == 1 && mesh->pParts[0]->indexCount == 6 && mesh->pTriangles[1].vertexIndex[2] == 3);
    REQUIRE(manager.textureBuffer[0] != NULL && manager.textureBuffer[0]->width == 4);

    // One of 2000 vertices or more fits no buffer. Its place in the buffers came from the file and was used later.
    static GfxVertex vertices[2500];
    Mesh large = {};
    large.pVertexData = (DWORD *)vertices;
    large.field_0x10 = 2500;
    large.triangleCount = 1;
    large.vertexBufferIndex = 123456;
    extern void Mesh_UploadVertices(Mesh *);
    Mesh_UploadVertices(&large);
    REQUIRE(large.vertexBufferIndex == 0 && large.field_0x10 == 0 && large.triangleCount == 0);
    printf("damaged models: %d of 40000 damaged ones refused, the intact one loads\n", refused);
    return 0;
}
