// The Packs folder an iPad or Android phone gets from a computer (platform/prepared_packs.h): the real export writes it, the
// real start of the game finds, checks and uses it. Made-up files only, no window.
#include "port/types.h"
#include "Graphics.h"
#include "Menu.h"
#include "SceneryPack.h"
#include "ScenerySHA256.h"
#include "Texture.h"
#include "platform/platform.h"
#include "platform/prepared_packs.h"
#include "platform/testing.h"
#include "port/sys.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <string>
#include <vector>

namespace fs = std::filesystem;

extern void FrontendMenu_BuildScreenOptions(void);
extern Menu *FrontendMenu_GetScreenOptions(void);

static std::string step;
static std::vector<std::string> messages;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "prepared packs: %s: line %d: %s\n", step.c_str(), __LINE__, #x); \
    if (!messages.empty()) fprintf(stderr, "last message: %s\n", messages.back().c_str()); exit(1); } } while (0)

static fs::path root, data, user, source, textures;

static std::string Load(const fs::path &path)
{
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), {});
}

static void Save(const fs::path &path, const std::string &bytes)
{
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    out.write(bytes.data(), (std::streamsize)bytes.size());
    out.close();
    CHECK(out);
}

static bool Contains(const std::string &text, const std::string &part) { return text.find(part) != text.npos; }

static bool MessageBox(const SDL_MessageBoxData *box, int *button)
{
    messages.emplace_back(box->message);
    *button = 0;
    return true;
}

static bool Start(std::vector<std::string> extra = {})
{
    CHECK(SDL_SetEnvironmentVariable(SDL_GetEnvironment(), "SDL_VIDEODRIVER", "dummy", true));
    SDL_UnsetEnvironmentVariable(SDL_GetEnvironment(), "OPENCMR2_DATA");
    std::vector<std::string> args = {"prepared_packs", "--user-dir", user.u8string(), "--data", data.u8string()};
    args.insert(args.end(), extra.begin(), extra.end());
    std::vector<char *> argv;
    for (auto &arg : args)
        argv.push_back(arg.data());
    messages.clear();
    return Platform_Init((int)argv.size(), argv.data());
}

static std::string ReadScenery(const char *name)
{
    char text[64] = {};
    SysFile *file = Sys_OpenSceneryFile(name);
    if (file == nullptr)
        return "";
    Sys_ReadFile(file, text, sizeof text - 1);
    Sys_CloseFile(file);
    return text;
}

// A picture like the converter's: 32 bits, a clear left half and a solid right half.
static std::string Tga(unsigned w, unsigned h)
{
    std::string out(18, '\0');
    out[2] = 2; out[12] = (char)(w & 255); out[13] = (char)(w >> 8); out[14] = (char)(h & 255); out[15] = (char)(h >> 8);
    out[16] = 32; out[17] = 8;
    for (unsigned y = 0; y < h; y++)
        for (unsigned x = 0; x < w; x++) {
            const char pixel[4] = {10, 90, 40, (char)(x < w / 2 ? 0 : 255)};
            out.append(pixel, 4);
        }
    return out;
}
static unsigned Width(const std::string &tga) { return (unsigned char)tga[12] | (unsigned char)tga[13] << 8; }
static unsigned Height(const std::string &tga) { return (unsigned char)tga[14] | (unsigned char)tga[15] << 8; }

static const char kManifest[] = "tree\tfinhit.bfl\ttre_a.dds\ttrees/a/a.obj\t\t5\n";

static void MakeSources()
{
    for (const char *path : {"Game/Bigfiles/common.bfl", "FrontEnd/common.bfl", "Sounds/surface.bfl",
                             "CountrySpecific/Europe/EnglishText.bfl", "SetupRep/640/common.bfl"})
        Save(data / path, "fixture");
    Save(user / "opencmr2.ini", "[install]\nmenu_shortcut = 0\n");
    Save(source / "manifest.tsv", kManifest);
    Save(source / "source-identities.tsv", "finhit.bfl/tre_a.dds\tx\ty\n");
    Save(source / "prepared.json", "{}");
    Save(source / "trees/a/a.obj", "synthetic tree");
    Save(source / "trees/a/a.mtl", "synthetic material");
    Save(source / "trees/a/large.tga", Tga(1024, 640));
    Save(source / "trees/a/small.tga", Tga(512, 64));
    Save(source / "trees/a/shape.json", "{}");
    Save(source / "spectators/b/frame-00.tga", Tga(640, 640));
    Save(textures / "uprez-textures.tsv", "OPENCMR2-UPREZ-TEXTURES-1\n");
    Save(textures / "road.rgba", "synthetic pixels");
}

static PreparedPacks::Source Everything(bool light)
{
    PreparedPacks::Source out;
    out.sceneryDir = source.u8string() + "/";
    out.textureDir = textures.u8string() + "/";
    out.options = {{"video.tree_wind", 1}, {"video.texture_uprez", 1}, {"video.generic_strips", 1}};
    out.light = light;
    return out;
}

static fs::path Packs() { return data.parent_path() / "Packs"; }
static void NewPacks()
{
    fs::remove_all(Packs());
    PreparedPacks::Pack pack;
    std::string problem;
    CHECK(PreparedPacks::Write(data.parent_path().u8string(), Everything(true), pack, problem));
}

static void Export()
{
    step = "export";
    const fs::path out = root / "export";
    fs::create_directories(out);
    PreparedPacks::Pack pack;
    std::string problem;
    CHECK(PreparedPacks::Write(out.u8string(), Everything(true), pack, problem));
    CHECK(pack.files == 9 && pack.bytes > 0);
    std::vector<std::string> files;
    for (const auto &entry : fs::recursive_directory_iterator(out))
        if (entry.is_regular_file())
            files.push_back(entry.path().lexically_relative(out).generic_u8string());
    CHECK(files.size() == 10);                       // nothing but what the game reads, and the list
    CHECK(!fs::exists(out / "Packs/scenery/prepared.json") && !fs::exists(out / "Packs/scenery/trees/a/shape.json"));
    // Light: a tree picture over 512 pixels becomes smaller and stays a picture the loader takes; the rest is copied.
    const std::string large = Load(out / "Packs/scenery/trees/a/large.tga");
    CHECK(Width(large) == 512 && Height(large) == 320 && large.size() == 18 + 512 * 320 * 4 && large[2] == 2 && large[16] == 32 && large[17] == 8);
    size_t solid = 0;
    for (size_t i = 18 + 3; i < large.size(); i += 4)
        solid += (unsigned char)large[i] >= 128;
    CHECK(solid == 256 * 320);                       // as much leaf as before
    CHECK((unsigned char)large[large.size() - 3] == 90);
    CHECK(Load(out / "Packs/scenery/trees/a/small.tga") == Load(source / "trees/a/small.tga"));
    CHECK(Load(out / "Packs/scenery/spectators/b/frame-00.tga") == Load(source / "spectators/b/frame-00.tga"));
    CHECK(Width(Load(source / "trees/a/large.tga")) == 1024); // the computer's own pack is only read

    step = "export never replaces a folder";
    Save(out / "Packs/mine.txt", "mine");
    CHECK(!PreparedPacks::Write(out.u8string(), Everything(true), pack, problem) && Contains(problem, "already there"));
    CHECK(Load(out / "Packs/mine.txt") == "mine");

    step = "full export";
    fs::create_directories(root / "full");
    CHECK(PreparedPacks::Write((root / "full").u8string(), Everything(false), pack, problem));
    CHECK(Load(root / "full/Packs/scenery/trees/a/large.tga") == Load(source / "trees/a/large.tga"));

    // The Android import reads the list with code of its own: SceneryPackTest.kt holds the same text.
    step = "text of the list";
    Save(root / "small/manifest.tsv", "tree\tfinhit.bfl\ttre_a.dds\ttrees/a.obj\t\t5\n");
    Save(root / "small/trees/a.obj", "a tree");
    fs::create_directories(root / "text");
    CHECK(PreparedPacks::Write((root / "text").u8string(), {(root / "small").u8string() + "/", "", {{"video.tree_wind", 1}}, true}, pack, problem));
    CHECK(Load(root / "text/Packs/packs.tsv") ==
          "OPENCMR2-PACKS-1\noption\tvideo.tree_wind\t1\n"
          "file\t41\t6bf56579208c52b7ffbf9ccf0c3456d08c810f48c9d5daeccbdb938cc4c9bf20\tscenery/manifest.tsv\n"
          "file\t6\t3772490f916f9552aaf44abb1c0046039eaa558e619f9d8ad48ac9c9af5e49b8\tscenery/trees/a.obj\n"
          "sha256\tfaa4e288caeb03927bc79b99c52c29a85871d08224c090ae844b28cdb37e5afe\n");

    step = "export by command line";
    fs::create_directories(root / "command");
    CHECK(Start({"--scenery-dir", source.u8string(), "--tree-wind", "on", "--export-packs", (root / "command").u8string()}));
    CHECK(Platform_IsPrepareOnly());
    Platform_Shutdown();
    CHECK(Contains(Load(root / "command/Packs/packs.tsv"), "option\tvideo.tree_wind\t1\n"));
    CHECK(Contains(Load(root / "command/Packs/packs.tsv"), "option\tvideo.texture_uprez\t0\n"));
    CHECK(!Start({"--export-packs", (root / "full").u8string()}));
    CHECK(!Start({"--export-packs-size", "medium"}) && !Start({"--prepared-packs", "2"}) && !Start({"--packs-dir="}));
    fs::create_directories(root / "nothing");
    CHECK(!Start({"--export-packs", (root / "nothing").u8string()}) && fs::is_empty(root / "nothing"));
    CHECK(!Start({"--scenery-dir", source.u8string(), "--export-packs", (root / "no such folder").u8string()}));
}

static void Unused()
{
    CHECK(!Sys_HasPreparedPacks() && !Sys_HasSceneryDirectory() && !*Sys_GetTextureDirectory());
    CHECK(Sys_OpenSceneryFile("manifest.tsv") == nullptr);
    CHECK(Sys_GetOption("video.tree_wind", 0) == 0 && Sys_GetOption("video.texture_uprez", 0) == 0);
}

static void Found()
{
    step = "no folder";
    fs::remove_all(Packs());
    CHECK(Start() && messages.empty());
    Unused();
    FrontendMenu_BuildScreenOptions();
    const int rows = FrontendMenu_GetScreenOptions()->itemCount;
    Platform_Shutdown();

    step = "found and used";
    NewPacks();
    CHECK(Start() && messages.empty());
    CHECK(!Platform_IsPrepareOnly());
    CHECK(Sys_HasPreparedPacks() && Sys_HasSceneryDirectory());
    CHECK(ReadScenery("manifest.tsv") == kManifest && ReadScenery("trees/a/a.obj") == "synthetic tree");
    CHECK(fs::equivalent(fs::u8path(Sys_GetTextureDirectory()), Packs() / "textures"));
    CHECK(Sys_GetOption("video.tree_wind", 0) == 1 && Sys_GetOption("video.texture_uprez", 0) == 1);
    SceneryPack_LogStatus();                         // the game's own reader of the pack
    Platform_Shutdown();
    CHECK(Contains(Load(user / "opencmr2.log"), "scenery manifest=1 parsed mappings"));

    step = "a computer looks for no folder";
    Platform_SetTestDevicePacks(false);
    CHECK(Start() && messages.empty());
    Unused();
    Platform_Shutdown();
    CHECK(Start({"--packs-dir", Packs().u8string()}) && ReadScenery("manifest.tsv") == kManifest);
    Platform_Shutdown();
    Platform_SetTestDevicePacks(true);

    step = "folder written in small letters";
    fs::rename(Packs(), data.parent_path() / "other");
    fs::rename(data.parent_path() / "other", data.parent_path() / "packs");
    CHECK(Start() && Sys_HasSceneryDirectory());
    Platform_Shutdown();
    fs::remove_all(data.parent_path() / "packs");
    NewPacks();

    step = "the player's choices come first";
    CHECK(Start({"--prepared-packs", "0"}));
    CHECK(!Sys_HasSceneryDirectory() && !*Sys_GetTextureDirectory() && Sys_GetOption("video.tree_wind", 0) == 0);
    Platform_Shutdown();
    CHECK(Start({"--tree-wind", "off", "--textures", "original"}));
    CHECK(Sys_HasSceneryDirectory() && !*Sys_GetTextureDirectory() && Sys_GetOption("video.tree_wind", 1) == 0);
    Platform_Shutdown();
    Save(root / "own/manifest.tsv", "my own");
    CHECK(Start({"--scenery-dir", (root / "own").u8string()}) && ReadScenery("manifest.tsv") == "my own");
    Platform_Shutdown();
    Save(user / "opencmr2.ini", "[install]\nmenu_shortcut = 0\n[video]\ntree_wind = 0\n");
    CHECK(Start() && Sys_HasSceneryDirectory() && Sys_GetOption("video.tree_wind", 1) == 0);
    Platform_Shutdown();

    step = "off and on in Options > Graphics > Screen";
    Save(user / "opencmr2.ini", "[install]\nmenu_shortcut = 0\n");
    static Graphics graphics;
    g_pGraphics = &graphics;
    for (int on = 0; on < 2; on++) {
        CHECK(Start());
        CHECK((Sys_HasSceneryDirectory() != 0) == (on == 0) && Sys_HasPreparedPacks()); // as the last start left it
        FrontendMenu_BuildScreenOptions();
        Menu *menu = FrontendMenu_GetScreenOptions();
        CHECK(menu->itemCount == rows + 1);
        menu->pfnCallback0(menu, 0);
        MenuItem *row = &menu->items[rows - 1], *ok = &menu->items[rows];
        CHECK(row->min == 2 && row->max == on && ok->type == 1);
        static Texture picture;
        strcpy(picture.name, "tre_a");
        SceneryPack_RegisterSource(&picture, "menu picture", 12); // the loader reads its list while the menu loads
        const std::string before = Load(user / "opencmr2.ini");
        ok->action(menu, ok);
        CHECK(Load(user / "opencmr2.ini") == before); // nothing changed, nothing saved
        row->max ^= 1;
        ok->action(menu, ok);
        CHECK((Sys_HasSceneryDirectory() != 0) == (on == 1) && (*Sys_GetTextureDirectory() != 0) == (on == 1));
        CHECK(Sys_GetOption("video.tree_wind", 0) == on);
        const std::string lists = "scenery pack: 1 mappings";
        SceneryPack_RegisterSource(&picture, "stage picture", 13);
        Platform_Shutdown();
        const std::string log = Load(user / "opencmr2.log");
        CHECK(Contains(log, lists) && log.find(lists) == log.rfind(lists)); // read once: before turning off, after turning on
        SceneryPack_Clear();
        CHECK(Contains(Load(user / "opencmr2.ini"), on ? "prepared_packs = 1" : "prepared_packs = 0"));
    }
    Save(user / "opencmr2.ini", "[install]\nmenu_shortcut = 0\n");
}

// The list with other lines and a fitting checksum: what a mistaken or hostile list looks like.
static void Relist(const std::function<std::string(std::string)> &change)
{
    std::string list = Load(Packs() / "packs.tsv");
    list = change(list.substr(0, list.rfind("sha256\t")));
    Save(Packs() / "packs.tsv", list + "sha256\t" + SceneryIdentity::SHA256(list.data(), list.size()) + "\n");
}
static std::string FileLine(const std::string &path, const std::string &bytes)
{
    return "file\t" + std::to_string(bytes.size()) + "\t" + SceneryIdentity::SHA256(bytes.data(), bytes.size()) + "\t" + path + "\n";
}

static void Damaged()
{
    const std::string outside = "outside the folder";
    Save(data.parent_path() / "outside.txt", outside);
    Save(data.parent_path() / "outside.tsv", outside);
    const auto adds = [&](const std::string &line) { return [=] { Relist([=](std::string list) { return list + line; }); }; };
    const struct { const char *name; std::function<void()> harm; const char *says; } cases[] = {
        {"no list", [] { fs::remove(Packs() / "packs.tsv"); }, "packs.tsv is missing"},
        {"folder in a folder", [] { fs::rename(Packs(), data.parent_path() / "x"); fs::create_directories(Packs());
                                    fs::rename(data.parent_path() / "x", Packs() / "Packs"); }, "packs.tsv is missing"},
        {"another list", [] { Relist([](std::string) { return std::string("OPENCMR2-SOMETHING-1\n"); }); }, "is not a list"},
        {"later version", [] { Relist([](std::string list) { return list.replace(0, 16, "OPENCMR2-PACKS-2"); }); }, "another version"},
        {"list cut short", [] { const std::string list = Load(Packs() / "packs.tsv"); Save(Packs() / "packs.tsv", list.substr(0, list.size() / 2)); }, "damaged"},
        {"lines lost, end kept", [] { std::string list = Load(Packs() / "packs.tsv"); const size_t at = list.find("file\t");
                                      Save(Packs() / "packs.tsv", list.erase(at, list.find('\n', at) + 1 - at)); }, "damaged"},
        {"unknown line", adds("folder\tscenery\n"), "damaged"},
        {"size is no number", adds("file\t-1\tx\tscenery/trees/a/a.obj2\n"), "damaged"},
        {"path upwards", adds(FileLine("scenery/../../outside.txt", outside)), "outside itself"},
        {"path upwards at the start", adds(FileLine("../outside.txt", outside)), "outside itself"},
        {"path from the root", adds(FileLine((data.parent_path() / "outside.txt").generic_u8string(), outside)), "outside itself"},
        {"path with a drive", adds(FileLine("scenery/C:/outside.txt", outside)), "outside itself"},
        {"path with backslashes", adds(FileLine("scenery\\..\\..\\outside.txt", outside)), "outside itself"},
        {"path elsewhere in the folder", adds(FileLine("packs.tsv", outside)), "outside itself"},
        {"file named twice", adds(FileLine("scenery/trees/A/a.obj", "synthetic tree")), "twice"},
        {"file missing", [] { fs::remove(Packs() / "scenery/trees/a/a.obj"); }, "Files are missing: 1, for example scenery/trees/a/a.obj"},
        {"file half copied", [] { fs::resize_file(Packs() / "scenery/trees/a/large.tga", 1000); }, "wrong size: 1, for example scenery/trees/a/large.tga"},
        {"file too long", [] { Save(Packs() / "textures/road.rgba", "synthetic pixels and more"); }, "wrong size"},
        {"folder instead of a file", [] { fs::remove(Packs() / "textures/road.rgba"); fs::create_directories(Packs() / "textures/road.rgba"); }, "missing"},
        {"other pack list of the same size", [] { std::string text = kManifest; text[5] = 'x'; Save(Packs() / "scenery/manifest.tsv", text); }, "scenery/manifest.tsv is not the one"},
        {"option of the game", adds("option\tvideo.fov\t1\n"), "video.fov"},
        {"option out of range", adds("option\tvideo.tree_wind\t7\n"), "video.tree_wind"},
        {"no pack inside", [] { Relist([](std::string) { return "OPENCMR2-PACKS-1\n" + FileLine("scenery/trees/a/a.obj", "synthetic tree"); }); }, "no pack"},
    };
    for (const auto &c : cases) {
        step = c.name;
        NewPacks();
        c.harm();
        CHECK(Start());                              // the game starts, with its own scenery and one message
        Unused();
        CHECK(messages.size() == 1 && Contains(messages[0], c.says));
        Platform_Shutdown();
        CHECK(Contains(Load(user / "opencmr2.log"), "not used"));
        // Named on the command line the same folder stops the start instead.
        CHECK(!Start({"--packs-dir", Packs().u8string()}) && messages.empty());
        CHECK(Start({"--prepared-packs", "0"}) && messages.empty()); // turned off: no message either
        Platform_Shutdown();
    }

    for (const char *linked : {"scenery/trees", "scenery/trees/a/a.obj", "packs.tsv"}) {
        step = std::string("link at ") + linked;
        NewPacks();
        const fs::path away = data.parent_path() / "away";
        fs::remove_all(away);
        fs::rename(Packs() / linked, away);
        std::error_code error;
        fs::is_directory(away) ? fs::create_directory_symlink(away, Packs() / linked, error)
                               : fs::create_symlink(away, Packs() / linked, error);
        if (error) {
#ifdef _WIN32
            printf("prepared packs: this Windows account may not make links, %s not tried\n", linked);
            continue;
#endif
            CHECK(!"create link");
        }
        CHECK(Start() && messages.size() == 1);
        Unused();
        Platform_Shutdown();
        std::string problem;
        PreparedPacks::Pack pack;
        CHECK(fs::exists(Packs() / linked));
        if (std::string(linked) != "packs.tsv") {    // nor is a link ever exported
            const PreparedPacks::Source from{(Packs() / "scenery").u8string() + "/", "", {}, true};
            fs::create_directories(root / "links");
            CHECK(!PreparedPacks::Write((root / "links").u8string(), from, pack, problem) && Contains(problem, "link"));
            CHECK(fs::is_empty(root / "links"));
        }
    }
}

int main()
{
    root = fs::canonical(fs::temp_directory_path()) / ("opencmr2-packs-" + std::to_string(SDL_GetPerformanceCounter()));
    data = root / fs::u8path(u8"device ñ") / "Data";
    user = root / "user";
    source = root / "computer/scenery-shell-1";
    textures = root / "computer/uprez-textures-1";
    MakeSources();
    const PlatformTestDialogs dialogs{nullptr, MessageBox};
    Platform_SetTestDialogs(&dialogs);
    Platform_SetTestDevicePacks(true);
    Export();
    Found();
    Damaged();
    Platform_SetTestDialogs(nullptr);
    fs::remove_all(root);
    puts("prepared packs: ok");
    return 0;
}
