// The prepared packs (3D trees, crowds, better textures) as one folder that can be carried to a device without the
// Python tools: --export-packs writes it, an iPad or Android phone finds it beside the game data. docs/PREPARED-PACKS.md.
#ifndef OPENCMR2_PREPARED_PACKS_H
#define OPENCMR2_PREPARED_PACKS_H
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>

namespace PreparedPacks {

// Folder name on the device, beside the game data, and the list of its files.
constexpr const char kFolder[] = "Packs";
constexpr const char kList[] = "packs.tsv";
// First line of the list. A change that older games cannot read needs a new number.
constexpr const char kHeader[] = "OPENCMR2-PACKS-";
constexpr int kVersion = 1;
// Longest edge of a tree picture in the light selection.
constexpr unsigned kLightEdge = 512;

// The options that do nothing without a pack, with the value the game uses when nobody chose one. They travel with it.
struct PackOption { const char *key; int fallback; };
constexpr PackOption kOptions[] = {
    {"video.scenery_overrides", 1}, {"video.tree_overrides", 1}, {"video.spectator_overrides", 1},
    {"video.tree_wind", 0}, {"video.tree_rows", 0}, {"video.texture_uprez", 0}, {"video.smooth_cutouts", 0},
    {"video.generic_strips", 0}, {"video.strip_hedge", 0}, {"video.brush_volume", 0},
};

struct Pack {
    std::string sceneryDir, textureDir;  // UTF-8, end with '/'; empty when the folder has no such pack
    std::map<std::string, int> options;
    size_t files = 0;
    uint64_t bytes = 0;
};

// Checks the folder dir against its list: known version, undamaged list, every path inside the folder, every file there
// with its size, and the packs' own lists unchanged. pack is filled only when all of it holds; otherwise problem says why.
bool Read(const std::string &dir, Pack &pack, std::string &problem);

struct Source {
    std::string sceneryDir, textureDir;  // either may be empty
    std::map<std::string, int> options;
    bool light = true;                   // tree pictures at most kLightEdge
};

// Writes parent/Packs; never touches an existing one. pack tells how many files and bytes were written.
bool Write(const std::string &parent, const Source &source, Pack &pack, std::string &problem);

}
#endif
