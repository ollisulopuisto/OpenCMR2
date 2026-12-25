// Messages of another player's machine, which can hold anything, against the game's own handlers. The transport
// (net_session) checks who speaks and passes the contents on.
#include "damaged_file.h"
#include "FrontendMenus.h"
#include "Game.h"
#include "GameInfo.h"
#include "NetPlayers.h"
#include "NetworkLeaderboards.h"
#include "RallyData.h"
#include "port/net.h"

extern void NetRace_DispatchRacePacket(DWORD *, BYTE *);
extern void OptionMenu_HandleNetworkNotification(NetPlayerID *, BYTE *);
extern void FrontendNetwork_HandleHostMessage(NetPlayerID *, BYTE *);
extern int Network_PollReceivedMessageBuffer(DWORD *, void **);
extern void Network_AddRemoteSessionPlayer(char *, char *, NetPlayerID);
extern void NetPlayers_AddOrUpdatePlayerInfo(NetPlayerID *, NetPlayerInfo *, char);
extern void NetPlayers_BuildStageStandings(unsigned int);
extern void NetPlayers_UpdateOverallStandings(unsigned int);
extern void NetPlayers_BuildFinalClassification();
extern int NetPlayers_GetPlayerField8(int);
extern char *NetPlayers_GetStandingName(int, int);
extern NetClassification *NetPlayers_GetClassificationRecord(int);
extern BYTE *NetworkLeaderboard_GetPublishedBoard();
extern void RallyData_SetCountrySelectionBits(BYTE);
extern void RallyData_SetStageSelectionAndRefreshFlags(BYTE);
extern RallyDriverGroupTable *RallyData_GetDriverGroupTable();
extern char *g_networkChatLines[5];
extern NetClassification g_netClassification[8];

static NetPlayerID sender = 0x20001;

static void Race(const Bytes &message)
{
    Bytes copy = message;
    copy.resize(copy.size() + 0x400);   // as the receive buffer (Network_PollReceivedMessageBuffer)
    NetRace_DispatchRacePacket(&sender, copy.data());
}

// The buffer the messages arrive in: what follows a message in it are zeros, not an earlier message or another
// block of memory. Two players of this machine talk through the real session.
static void ReceiveBuffer()
{
    REQUIRE(CGame::CreateDirectPlay() && Net_InitializeConnection(0) == NET_OK);
    NetSessionDesc session = {};
    session.dwSize = sizeof(session);
    session.lpszSessionNameA = (char *)"test";
    REQUIRE(Net_Open(&session, NET_OPEN_CREATE) == NET_OK);
    NetPlayerID one = 0, two = 0, from = 0;
    NetName name = { sizeof(NetName), 0, (char *)"one", (char *)"one" };
    REQUIRE(Net_CreatePlayer(&one, &name, NULL, 0) == NET_OK && Net_CreatePlayer(&two, &name, NULL, 0) == NET_OK);
    const Bytes large(3000, 0xee);
    void *message = NULL;
    auto poll = [&] {
        for (int i = 0; i < 5; i++)     // the buffer grows first, and the message comes with the next call
            if (Network_PollReceivedMessageBuffer(&from, &message)) return true;
        return false;
    };
    REQUIRE(Net_Send(one, two, TRUE, large.data(), (DWORD)large.size()) == NET_OK);
    REQUIRE(poll() && from == one && memcmp(message, large.data(), large.size()) == 0);
    const BYTE kShort[] = { 8 };
    REQUIRE(Net_Send(one, two, TRUE, kShort, 1) == NET_OK);
    REQUIRE(poll() && *(BYTE *)message == 8);
    for (int i = 1; i < 0x1c4; i++) REQUIRE(((BYTE *)message)[i] == 0);
    REQUIRE(Net_Send(one, two, TRUE, NULL, 0) == NET_OK && !poll());
    REQUIRE(Net_Close() == NET_OK);
    CGame::ReleaseNetworkReceiveBuffer();
}

int main()
{
    DamagedFiles files;
    ReceiveBuffer();
    char name[64];
    memset(name, 'N', 63);
    name[63] = 0;
    Network_AddRemoteSessionPlayer(name, name, sender);

    // A player's own description: a car there is not, and an index into the car tables, which is not theirs to give.
    NetPlayerInfo info = {};
    info.id = 12345;
    info.flags = 0x80 | 31;
    info.field_0x8 = 0x01000000;
    NetPlayers_AddOrUpdatePlayerInfo(&sender, &info, 1);
    const int player = NetPlayers_FindPlayerIndexByID((int)sender);
    REQUIRE(player == 6 && NetPlayers_IsPlayerPresent(player));
    REQUIRE(NetPlayers_GetPlayerField8(player) == 0 && NetPlayers_GetCarSelection(player) < 22);
    info.flags = 0x80 | 21;
    NetPlayers_AddOrUpdatePlayerInfo(&sender, &info, 1);
    REQUIRE(NetPlayers_GetPlayerField8(player) == 0 && NetPlayers_GetCarSelection(player) == 21);

    // Split and stage times: the number of the split is an index.
    static NetPlayer players[8];
    static unsigned int splits[8], stages[10];
    for (int type : { 8, 9 }) {
        for (int index = 0; index < 256; index++) {
            memcpy(players, g_netPlayers, sizeof(players));
            memcpy(splits, g_netSplitBest, sizeof(splits));
            memcpy(stages, g_netStageBest, sizeof(stages));
            Bytes message = { (unsigned char)type, (unsigned char)index, 0, 0 };
            Put32(message, 0x1234 + index);
            Race(message);
            const bool valid = index >= 1 && index <= (type == 8 ? 8 : 10);
            REQUIRE((memcmp(players, g_netPlayers, sizeof(players)) != 0) == valid);
            if (!valid) REQUIRE(memcmp(splits, g_netSplitBest, sizeof(splits)) == 0 && memcmp(stages, g_netStageBest, sizeof(stages)) == 0);
            OptionMenu_HandleNetworkNotification(&sender, &message[0]);
        }
    }
    REQUIRE(g_netPlayers[player].splits[2] == 0x1234 + 3 && g_netPlayers[player].stageTimes[4] == 0x1234 + 5);
    REQUIRE(g_netSplitBest[2] == 0x1234 + 3 && g_netStageBest[4] == 0x1234 + 5);

    // Chat: a line of any length, cut to the 256 characters a line has. The pointers to the lines follow them.
    Bytes chat(1, 0);
    chat.resize(5000, 'c');
    for (int i = 0; i < 7; i++) Race(chat);
    for (char *line : g_networkChatLines) {
        REQUIRE(strlen(line) == 255 && memcmp(line, name, 63) == 0 && memcmp(line + 63, " > ccc", 6) == 0);
    }
    Race({ 0, 'h', 'i', 0 });
    REQUIRE(std::string(g_networkChatLines[0]) == std::string(name) + " > hi");

    // Tables of results hold three letters of a name; the player's are 63 long.
    NetPlayers_BuildStageStandings(100);
    NetPlayers_UpdateOverallStandings(100);
    NetPlayers_BuildFinalClassification();
    bool stage = false, overall = false, final = false;
    for (int i = 0; i < 8; i++) {
        stage = stage || (g_netStandings2[i].index == player && !strcmp(NetPlayers_GetStandingName(i, 0), "NNN"));
        overall = overall || (g_netStandings[i].index == player && !strcmp(NetPlayers_GetStandingName(i, 1), "NNN"));
        final = final || (g_netClassification[i].id == (int)sender && !strcmp(NetPlayers_GetClassificationRecord(i)->name, "NNN"));
    }
    REQUIRE(stage && overall && final);

    // A leaderboard whose names do not end.
    Bytes board = { 0x11, 1, 0, 0 };
    board.resize(4 + sizeof(NetworkLeaderboard), 'Z');
    Race(board);
    REQUIRE(NetworkLeaderboard_GetPublishedBoard() != NULL);
    for (const NetworkLeaderboardEntry &entry : ((NetworkLeaderboard *)NetworkLeaderboard_GetPublishedBoard())->entries)
        REQUIRE(strlen(entry.name) == 3);

    // The host's setup: a rally and a stage there are, and weather classes that are.
    Menu &menu = *FrontendMenu_GetNetworkSessionSetup();   // the player's car and gearbox are read from it
    menu.itemCount = 2;
    menu.items[0].value = 1;
    menu.items[1].value = 2;
    static const int kSetup = 0x1c4;
    auto setup = [](int mode, int country, int stageNumber, int weather) {
        Bytes message = { 3, 0, 0, 0 };
        Put32(message, (uint32_t)(mode | country << 8 | stageNumber << 12));
        message.resize(0x18, 1);
        while (message.size() < 0x18 + 0x140) Put32(message, (uint32_t)weather);
        message.resize(kSetup + 0x400, 0);
        Set32(message, 0x1bc, (uint32_t)weather);
        FrontendNetwork_HandleHostMessage(&sender, message.data());
    };
    RallyData_SetCountrySelectionBits(2);
    RallyData_SetStageSelectionAndRefreshFlags(4);
    setup(9, 7, 10, 8);
    REQUIRE(RallyDataCountryIndex() == 7 && RallyDataStageIndex() == 10);
    const RallyDriverGroupTable &table = *RallyData_GetDriverGroupTable();
    REQUIRE(table.pairing.pairs[19][1] == 8 && table.pairing.skills[0] == 8 && table.field_0x53c == 8);
    setup(9, 8, 3, 1);
    setup(10, 3, 11, 1);
    setup(8, 15, 0, 1);
    REQUIRE(RallyDataCountryIndex() == 7 && RallyDataStageIndex() == 10 && table.pairing.skills[0] == 8);
    for (int weather : { 9, -1, 0x7fffffff, (int)0x80000000 }) {
        setup(9, 1, 2, weather);
        REQUIRE(RallyDataCountryIndex() == 1 && RallyDataStageIndex() == 2);
        for (int i = 0; i < 20; i++)
            REQUIRE(table.pairing.pairs[i][0] == 0 && table.pairing.pairs[i][1] == 0 && table.pairing.skills[i] == 0);
        REQUIRE(table.field_0x53c == 0);
    }
    puts("damaged messages: every index, text and class of another machine stays in its table");
    return 0;
}
