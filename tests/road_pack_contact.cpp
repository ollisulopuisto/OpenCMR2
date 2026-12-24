// A prepared road pack changes what a stage looks like, never what the cars drive on: with Finland 1's pack in place the
// game loads the pack's road model but its own contact surface, and every original file stays as it was. France 1 is the
// one stage whose contact is replaced on purpose, together with its road; it shows that the check can see a replacement.
//
// The game accepts only files with known SHA-256 sums, and the real ones are not in the repository. So CurvedRoad.cpp
// is compiled here with a stand-in checksum: a made-up file simply carries the sum it answers to in its last 64 bytes.
#include "port/types.h"
#include "GenericFileLoader.h"
#include "StageGates.h"
#include "StageTiming.h"
#include "ScenerySHA256.h"
#include "TrackCollisionData.h"
#include "port/sys.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

static std::string packDir;
static const char *PackDirectory() { return packDir.c_str(); }
namespace SceneryIdentity {
static std::string StandIn(const void *data, size_t size)
{
    return size < 64 ? std::string() : std::string((const char *)data + size - 64, 64);
}
}
static bool exactEdges;   // the road pack's own contact test, for replaced contact only
static void ExactEdges(bool on);
#define SHA256 StandIn
#define Sys_GetRoadDirectory PackDirectory
#define Track_ResearchExactEdges ExactEdges
extern void Track_ResearchExactEdges(bool);
#include "../game/CurvedRoad.cpp"
#undef Track_ResearchExactEdges
#undef Sys_GetRoadDirectory
#undef SHA256
extern void Track_ResearchExactEdges(bool);
static void ExactEdges(bool on) { exactEdges = on; Track_ResearchExactEdges(on); }

extern BYTE g_unk0x00538130[0x40];   // the stage's name
StageFile *StageTiming_GetStageFile3(void);
void Race_LoadHPCData(void);

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "road pack contact, %s: line %d: %s\n", stage.c_str(), __LINE__, #x); return 1; } } while (0)

static std::vector<char> File(const char *sum, char fill)   // zeros where the collision tables have their counts: no tables
{
    std::vector<char> f(4096, 0);
    f[2048] = fill;
    f.insert(f.end(), sum, sum + 64);
    return f;
}

struct Archive {
    std::vector<char> bytes, directory;
    void Add(const std::string &name, const std::vector<char> &file)
    {
        const unsigned header[3] = {(unsigned)file.size(), (unsigned)bytes.size(), (unsigned)name.size()};
        bytes.insert(bytes.end(), file.begin(), file.end());
        directory.insert(directory.end(), (const char *)header, (const char *)header + sizeof header);
        directory.insert(directory.end(), name.begin(), name.end());
        while (directory.size() % 4) directory.push_back(0);
    }
    void Close()
    {
        const int at = (int)bytes.size();
        bytes.insert(bytes.end(), directory.begin(), directory.end());
        bytes.insert(bytes.end(), (const char *)&at, (const char *)&at + 4);
    }
};

static void Write(const std::string &name, const std::vector<char> &file)
{
    std::ofstream(std::filesystem::path(packDir) / name, std::ios::binary).write(file.data(), (std::streamsize)file.size());
}

static int Stage(const StageGates::RoadStage &row, const StageGates::RoadVariant &variant, bool foreign)
{
    const std::string stage = row.stage;
    const std::string wrong(64, '0');
    Archive a;
    a.Add("temp.c3d", File(foreign ? wrong.c_str() : variant.c3d, 1));
    a.Add(stage + ".hpc", File(row.hpc, 2));
    a.Add(stage + "fin.dat", File(row.fin, 3));
    a.Add(stage + ".srf", File(row.srf, 4));
    a.Close();
    const std::vector<char> before = a.bytes;
    GenericFile *file = (GenericFile *)StageTiming_GetStageFile3();
    file->buffer = a.bytes.data();
    file->fileSize = (unsigned)a.bytes.size();
    file->didFileLoad = TRUE;
    snprintf((char *)g_unk0x00538130, sizeof g_unk0x00538130, "%s", row.stage);

    const int depth = CGame::GetCallbackCount();
    CurvedRoad_Begin(file, row.stage);
    g_trackCollisionBlock = nullptr;
    Race_LoadHPCData();
    char *original = a.bytes.data() + 4096 + 64;
    const bool replaced = !foreign && stage == "fra01";
    CHECK((CurvedRoad_Render() != nullptr) == !foreign);
    if (!foreign) CHECK(!memcmp((char *)CurvedRoad_Render() + CurvedRoad_RenderSize() - 64, variant.renderHash, 64));
    CHECK(((char *)g_trackCollisionBlock == original) == !replaced);
    if (replaced) CHECK(g_trackCollisionBlock == CurvedRoad_Contact());
    CHECK(exactEdges == replaced);
    CHECK(a.bytes == before);   // finish line, surfaces and all else
    CGame::UnwindCallbacks(depth);
    CHECK(!CurvedRoad_Render() && !CurvedRoad_Contact() && !exactEdges);   // nothing is left for the next stage
    file->buffer = nullptr; file->fileSize = 0; file->didFileLoad = FALSE;
    return 0;
}

int main()
{
    namespace fs = std::filesystem;
    const std::string stage = "setup";
    packDir = (fs::temp_directory_path() / ("cmr-road-pack-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()))).string();
    fs::create_directories(packDir);
    int failed = 0, stages = 0;
    bool finland = false;
    for (const StageGates::RoadStage &row : StageGates::roadStages) {
        for (int i = 0; i < row.variantCount; i++) {
            Write(row.variants[i].renderFile, File(row.variants[i].renderHash, 5));
            // A pack with a contact file for every stage: it is only taken where it belongs.
            const char *sum = row.contactHash ? row.contactHash : row.hpc;
            Write(row.contactFile ? row.contactFile : "hi-curved.hpc", File(sum, 6));
            Write(std::string(row.stage) + ".hpc", File(row.hpc, 6));
        }
        for (int i = 0; i < row.variantCount && !failed; i++) {
            failed = Stage(row, row.variants[i], false) || Stage(row, row.variants[i], true);
            stages++;
        }
        finland |= !strcmp(row.stage, "fin01");
    }
    std::error_code ignored;
    fs::remove_all(packDir, ignored);
    if (failed) return 1;
    CHECK(finland && stages >= 3);
    puts("road pack contact: Finland 1 drives on the original surface, France 1 on the pair's");
    return 0;
}
