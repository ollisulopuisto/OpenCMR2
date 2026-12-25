// Player profiles (.pps) and network leaderboards of someone else, or cut short, in the game's own lists.
#include "damaged_file.h"
#include "InstallInfo.h"
#include "NetworkLeaderboards.h"
#include "RegKey.h"
#include "SavedGame.h"

extern void Profile_RebuildFileList();
extern int Profile_GetFileCount();
extern BYTE *Profile_GetFileIdentifier(int);
extern BYTE Profile_LoadAndLinkSavedRecord(int, int);
extern char *Profile_BuildSavePath(char *);

static Bytes ProfileOf(const char *name, unsigned car)
{
    DriverProfile profile = {};
    strcpy(profile.identifier.name, name);
    strcpy(profile.name, "Somebody");
    profile.options = car;
    return Bytes((BYTE *)&profile, (BYTE *)&profile + sizeof(profile));
}

int main()
{
    DamagedFiles files;
    REQUIRE(CInstallInfo::LoadInstallPathsFromRegistry() != 0);
    const Bytes good = ProfileOf("AAA", 21);
    Bytes endless = ProfileOf("BBB", 1), longName = good;
    memset(&endless[offsetof(DriverProfile, identifier)], 'B', sizeof(DriverProfileIdentifier));
    memset(&longName[offsetof(DriverProfile, name)], 'C', 0x30);
    const std::filesystem::path folder = files.NewDirectory() / "pps";
    char identifier[12] = "AAA";
    std::string saved = Profile_BuildSavePath(identifier);
    DamagedFiles::Save(folder / saved.substr(saved.find_last_of('\\') + 1), good);
    DamagedFiles::Save(folder / "b.pps", endless);
    DamagedFiles::Save(folder / "c.pps", longName);
    DamagedFiles::Save(folder / "d.pps", ProfileOf("DDD", 22));
    DamagedFiles::Save(folder / "e.pps", Bytes());
    DamagedFiles::Save(folder / "f.pps", Bytes(good.begin(), good.begin() + 0x14));
    DamagedFiles::Save(folder / "g.pps", Bytes(good.begin(), good.end() - 1));
    Profile_RebuildFileList();
    REQUIRE(Profile_GetFileCount() == 1 && !strcmp((char *)Profile_GetFileIdentifier(0), "AAA"));
    REQUIRE(Profile_LoadAndLinkSavedRecord(0, 0) == 1 && g_saveSlots[0].car == 21);
    REQUIRE(!strcmp(g_saveProfiles[g_saveSlots[0].category].name, "Somebody"));
    // It changed after it was listed: refused when it is loaded.
    for (const Bytes &bad : { Bytes(good.begin(), good.begin() + 40), longName, ProfileOf("AAA", 31) }) {
        DamagedFiles::Save(folder / saved.substr(saved.find_last_of('\\') + 1), bad);
        REQUIRE(Profile_LoadAndLinkSavedRecord(0, 0) == 0 && g_saveSlots[0].car == 21);
    }

    NetworkLeaderboardsFile boards = {};
    auto load = [&](int id, int total) {
        boards.leaderboardID = id;
        boards.totalLeaderboards = total;
        CNetworkLeaderboards::Reset();
        DamagedFiles::Save(files.NewDirectory() / "NetworkLeaderboards" / "leaderboards.nlb", Bytes((BYTE *)&boards, (BYTE *)(&boards + 1)));
        return CNetworkLeaderboards::LoadLeaderboards();
    };
    REQUIRE(sizeof(boards) == 0x2088);
    boards.leaderboards[1].isLoaded = 1;
    memset(boards.leaderboards[1].entries, 'Q', sizeof(boards.leaderboards[1].entries));
    REQUIRE(load(31, 32) && CNetworkLeaderboards::GetTotalLeaderboards() == 32 && CNetworkLeaderboards::GetLeaderboardId() == 31);
    REQUIRE(strlen(CNetworkLeaderboards::GetLoadedLeaderboard(1)->entries[5].name) == 3);
    REQUIRE(load(-1, 0));
    // The number of boards is where the next one is written.
    for (int bad : { 33, -1, 0x7fffffff })
        REQUIRE(!load(0, bad) && CNetworkLeaderboards::GetTotalLeaderboards() == 0);
    REQUIRE(!load(32, 1) && !load(-2, 1) && CNetworkLeaderboards::GetLeaderboardId() == -1);
    puts("damaged profiles: only whole ones with names that end and a car there is");
    return 0;
}
