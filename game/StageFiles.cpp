#include "StageFiles.h"
#include "AIReferenceRoute.h"
#include "AINetwork.h"
#include "LightZone.h"
#include "Mesh.h"
#include "RallyRouteNode.h"
#include "TrackCollisionData.h"
#include "port/sys.h"

#include <string.h>

namespace {

typedef unsigned long long U64;

// The file from its start on; a read past its end leaves zeros and ok false.
class FileCursor {
public:
    FileCursor(const BYTE *pData, size_t size) : pData(pData), size(size) {}
    const BYTE *Take(U64 bytes)
    {
        if (!ok || bytes > size - at) {
            ok = false;
            return NULL;
        }
        const BYTE *p = pData + at;
        at += (size_t)bytes;
        return p;
    }
    template <class T> T Read()
    {
        T value = 0;
        const BYTE *p = Take(sizeof(T));
        if (p != NULL)
            memcpy(&value, p, sizeof(T));
        return value;
    }
    bool ok = true;
    size_t at = 0;

private:
    const BYTE *pData;
    size_t size;
};

template <class T> T ReadAt(const BYTE *p, size_t at)
{
    T value;
    memcpy(&value, p + at, sizeof(T));
    return value;
}

} // namespace

const char *StageFile_FindCollisionFault(const BYTE *pData, size_t size)
{
    FileCursor file(pData, size);
    const BYTE *pLevels[5];
    int levelCounts[5];

    file.Take(8);
    for (int i = 0; i < 5; i++) {
        levelCounts[i] = file.Read<short>();
        if (levelCounts[i] < 0)
            return "quadtree";
    }
    file.Take(2);
    for (int i = 0; i < 5; i++)
        pLevels[i] = file.Take((U64)levelCounts[i] * sizeof(TrackQuadNode));
    const unsigned int vertexCount = file.Read<unsigned short>();
    file.Take(2 + (U64)vertexCount * sizeof(FixVector));
    const unsigned int triangleCount = file.Read<unsigned short>();
    file.Take(2);
    const BYTE *pTriangles = file.Take((U64)triangleCount * sizeof(TrackTriangle));
    const int indexCount = file.Read<int>();
    if (indexCount < 0)
        return "triangle list";
    const BYTE *pIndices = file.Take((U64)indexCount * sizeof(short));
    const int columns = file.Read<short>(), rows = file.Read<short>();
    if (!file.ok)
        return "size";

    // The grid is the first level.
    if (columns < 0 || rows < 0 || columns * rows > levelCounts[0])
        return "grid";
    for (unsigned int i = 0; i < triangleCount; i++)
        for (int k = 0; k < 3; k++)
            if (ReadAt<unsigned short>(pTriangles, i * sizeof(TrackTriangle) + k * 2) >= vertexCount)
                return "vertex numbers";
    for (int i = 0; i < indexCount; i++) {
        const int triangle = ReadAt<short>(pIndices, (size_t)i * 2);
        if (triangle < 0 || (unsigned int)triangle >= triangleCount)
            return "triangle list";
    }
    for (int level = 0; level < 5; level++) {
        for (int i = 0; i < levelCounts[level]; i++) {
            const TrackQuadNode node = ReadAt<TrackQuadNode>(pLevels[level], (size_t)i * sizeof(TrackQuadNode));
            if (node.triangleCount == -1) {     // sixteen children in the next level
                if (level == 4 || node.firstIndex < 0 || (U64)node.firstIndex + 16 > (U64)levelCounts[level + 1])
                    return "quadtree";
            } else if (node.triangleCount > 0 &&
                       (node.firstIndex < 0 || (U64)node.firstIndex + node.triangleCount > (U64)indexCount)) {
                return "quadtree";
            }
        }
    }
    return NULL;
}

const char *StageFile_FindAIFault(const BYTE *pData, size_t size, int nodes)
{
    FileCursor file(pData, size);
    int starts[6];

    for (int &start : starts)
        start = file.Read<int>();
    // The tables hold 5 routes, 39 descriptors, 9 networks and 8 reference routes, numbered from 1.
    const int routeCount = file.Read<signed char>();
    file.Take(3);
    if (routeCount < 0 || routeCount > 5)
        return "routes";
    for (int start : starts)
        if (start < 0 || start > routeCount)
            return "routes";
    const BYTE *pRoutes = file.Take(routeCount * 0x88);
    const int descriptorCount = file.Read<signed char>();
    file.Take(3);
    if (descriptorCount < 0 || descriptorCount > 39)
        return "descriptors";
    const BYTE *pDescriptors = file.Take(descriptorCount * 0x14);
    const int pointCount = file.Read<signed char>();
    file.Take(3);
    if (pointCount < 0 || pointCount > 8)
        return "reference routes";
    file.Take(pointCount * 0x10);
    const int networkCount = file.Read<signed char>();
    file.Take(3);
    if (networkCount < 0 || networkCount > 9)
        return "networks";
    const BYTE *pNetworks = file.Take(networkCount * 0x20);
    if (!file.ok)
        return "size";

    for (int i = 0; i < routeCount; i++) {
        const BYTE *pRoute = pRoutes + i * 0x88;
        const int entries = ReadAt<int>(pRoute, 0x84);
        if (entries < 0 || entries > 16)
            return "routes";
        for (int k = 0; k < entries; k++) {
            const int descriptor = (signed char)pRoute[6 + k * 8], point = (signed char)pRoute[7 + k * 8];
            if (descriptor < 1 || descriptor > descriptorCount || point < 1 || point > pointCount)
                return "routes";
        }
    }
    for (int i = 0; i < descriptorCount; i++) {
        for (int k = 0; k < 0x14; k += 4) {
            const int output = (signed char)pDescriptors[i * 0x14 + k], network = (signed char)pDescriptors[i * 0x14 + k + 1];
            if (network != 0 && (network < 0 || network > networkCount || output < 0 || output > 11))
                return "descriptors";
        }
    }
    for (int i = 0; i < networkCount; i++) {
        const BYTE *pNetwork = pNetworks + i * 0x20;
        const signed char *pSizes = (const signed char *)pNetwork + 0xc;
        const int layers = ReadAt<int>(pNetwork, 8);
        // Four rows of twelve values, the first of each row being the constant one.
        if (layers < 1 || layers > 4 || pSizes[0] > 7)
            return "networks";
        for (int k = 0; k < layers; k++) {
            if (pSizes[k] < 0 || pSizes[k] > 11)
                return "networks";
            if (k > 0)
                file.Take((U64)(pSizes[k - 1] + 1) * pSizes[k] * 4);
        }
        for (int k = 1; k <= pSizes[0]; k++) {
            // the values StageTiming_CollectDescriptorCarValues has; it leaves the game at any other
            const signed char input = (signed char)pNetwork[k];
            if (input < 0 || input > 20 || !(1u << input & 0x145f5bu))
                return "networks";
        }
    }
    file.Take(0x100);
    const size_t at = file.at;
    file.Take(370 * 0x10);
    file.Take((U64)pointCount * sizeof(AIReferenceRoute));
    // A longer route goes on in what follows, as in the original, but not past the file.
    if (!file.ok || nodes < 0 || (U64)nodes * 0x10 > size - at)
        return "size";
    if (pointCount > 0 && nodes > 370 && ((U64)nodes - 370) * 4 > size - file.at)
        return "size";
    return NULL;
}

const char *StageFile_FindShadowFault(const BYTE *pData, size_t size)
{
    FileCursor file(pData, size);

    file.Take(12 * 4);
    const int zoneCount = file.Read<unsigned short>();
    const BYTE *pZones = file.Take((U64)zoneCount * 0x14);
    if (!file.ok)
        return "size";
    U64 itemCount = 0;
    for (int zone = 0; zone < zoneCount; zone++)
        itemCount += ReadAt<unsigned short>(pZones, (size_t)zone * 0x14 + 2);
    const BYTE *pItems = file.Take(itemCount * 0x30);
    const BYTE *pMeshes = file.Take((U64)zoneCount * 0x14);
    if (!file.ok)
        return "size";
    for (int zone = 0; zone < zoneCount; zone++) {
        const int triangles = ReadAt<int>(pMeshes, (size_t)zone * 0x14), vertices = ReadAt<int>(pMeshes, (size_t)zone * 0x14 + 4);
        if (triangles < 0 || vertices < 0)
            return "meshes";
        file.Take((U64)vertices * 0x30);
        const unsigned int items = ReadAt<unsigned short>(pZones, (size_t)zone * 0x14 + 2);
        U64 owned = 0;
        for (unsigned int i = 0; i < items; i++, pItems += 0x30) {
            const int count = ReadAt<int>(pItems, 0x28);
            if (count < 0)
                return "items";
            owned += count;
        }
        if (owned > (U64)vertices)
            return "items";
    }
    for (int zone = 0; zone < zoneCount; zone++) {
        const int triangles = ReadAt<int>(pMeshes, (size_t)zone * 0x14), vertices = ReadAt<int>(pMeshes, (size_t)zone * 0x14 + 4);
        const int items = ReadAt<unsigned short>(pZones, (size_t)zone * 0x14 + 2);
        const BYTE *p = file.Take((U64)triangles * sizeof(MeshTriangle));
        if (p == NULL)
            return "size";
        for (int i = 0; i < triangles; i++, p += sizeof(MeshTriangle)) {
            const int item = ReadAt<int>(p, offsetof(MeshTriangle, textures));
            if (item < 0 || item >= items)
                return "triangles";
            for (int k = 0; k < 3; k++)
                if (ReadAt<unsigned short>(p, offsetof(MeshTriangle, vertexIndex) + k * 2) >= vertices)
                    return "triangles";
        }
    }
    for (int zone = 0; zone < zoneCount; zone++)
        file.Take((U64)ReadAt<int>(pMeshes, (size_t)zone * 0x14 + 4) * 4);
    return file.ok ? NULL : "size";
}

const char *StageFile_FindCallFault(const BYTE *pRoute, int nodes, const BYTE *pCalls, size_t size)
{
    size_t needed = 0;

    for (int i = 0; i < nodes; i++) {
        const BYTE id = pRoute[(size_t)i * sizeof(RallyRouteNode) + offsetof(RallyRouteNode, callId)];
        if (id != 0xff && (id + 1u) * 4 > needed)
            needed = (id + 1u) * 4;
    }
    return needed > (pCalls != NULL ? size : 0) ? "calls" : NULL;
}

void StageFile_Require(const char *name, const char *fault)
{
    if (fault != NULL)
        Sys_Fatal("The stage file %s is damaged (%s).\n\nIf you added a stage or other files to the game, "
                  "put the original ones back.", name, fault);
}
