#include "platform/prepared_packs.h"

#include "SceneryMip.h"
#include "SceneryPackFormat.h"
#include "ScenerySHA256.h"

#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <vector>

namespace fs = std::filesystem;

namespace PreparedPacks {
namespace {

const char kSceneryList[] = "scenery/manifest.tsv";
const char kTextureList[] = "textures/uprez-textures.tsv";
constexpr uintmax_t kMaxListBytes = 8 << 20;

bool ReadFile(const fs::path &path, std::string &out)
{
    std::ifstream file(path, std::ios::binary);
    if (!file)
        return false;
    out.assign(std::istreambuf_iterator<char>(file), {});
    return !file.bad();
}

bool EndsWith(const std::string &text, const char *end)
{
    const size_t n = strlen(end);
    return text.size() >= n && text.compare(text.size() - n, n, end) == 0;
}

bool Number(const std::string &text, uint64_t &out)
{
    if (text.empty() || text.size() > 15 || text.find_first_not_of("0123456789") != text.npos)
        return false;
    out = std::stoull(text);
    return true;
}

bool InsidePack(const std::string &path)
{
    if (path.compare(0, 8, "scenery/") != 0 && path.compare(0, 9, "textures/") != 0)
        return false;
    return SceneryFormat::SafePath(path);
}

const PackOption *FindOption(const std::string &key)
{
    for (const PackOption &option : kOptions)
        if (key == option.key)
            return &option;
    return nullptr;
}

std::string Lower(std::string text)
{
    for (char &c : text)
        if (c >= 'A' && c <= 'Z')
            c += 32;
    return text;
}

// No link on the way from the folder to the file: one could lead anywhere on the device.
bool HasLink(const fs::path &root, const std::string &path, std::map<std::string, bool> &checked)
{
    for (size_t at = path.find('/'); at != path.npos; at = path.find('/', at + 1)) {
        const std::string folder = path.substr(0, at);
        auto known = checked.find(folder);
        if (known == checked.end()) {
            std::error_code error;
            known = checked.emplace(folder, fs::is_symlink(root / fs::u8path(folder), error)).first;
        }
        if (known->second)
            return true;
    }
    std::error_code error;
    return fs::is_symlink(root / fs::u8path(path), error);
}

// An uncompressed 32-bit picture, as SceneryPack.cpp takes them, made smaller until its longest edge fits. Each step is the
// one the game uses for a picture's smaller levels, so leaves keep their share of the picture. Others stay as they are.
void Shrink(std::string &bytes)
{
    const auto *b = (const unsigned char *)bytes.data();
    if (bytes.size() < 18 || b[0] != 0 || b[1] != 0 || b[2] != 2 || b[16] != 32 || b[17] != 8)
        return;
    unsigned w = b[12] | b[13] << 8, h = b[14] | b[15] << 8;
    if (w == 0 || h == 0 || w > 4096 || h > 4096 || (w <= kLightEdge && h <= kLightEdge) ||
        bytes.size() < 18 + size_t(w) * h * 4)
        return;
    std::vector<uint8_t> pixels(b + 18, b + 18 + size_t(w) * h * 4);
    size_t opaque = 0;
    for (size_t i = 3; i < pixels.size(); i += 4)
        opaque += pixels[i] >= 128;
    const double coverage = double(opaque) / (double(w) * h);
    while (w > kLightEdge || h > kLightEdge) {
        pixels = SceneryMip::Down(pixels, w, h, coverage);
        w = w > 1 ? w / 2 : 1;
        h = h > 1 ? h / 2 : 1;
    }
    bytes.resize(18);
    bytes[12] = (char)(w & 255);
    bytes[13] = (char)(w >> 8);
    bytes[14] = (char)(h & 255);
    bytes[15] = (char)(h >> 8);
    bytes.append((const char *)pixels.data(), pixels.size());
}

// Every file below dir the game reads, as path relative to it. The packs also hold notes for the tools (.json).
bool Collect(const fs::path &dir, std::initializer_list<const char *> kinds, std::set<std::string> &out,
             std::string &problem)
{
    std::error_code error;
    for (fs::recursive_directory_iterator it(dir, error), end; !error && it != end; it.increment(error)) {
        const std::string path = it->path().lexically_relative(dir).generic_u8string();
        if (it->is_symlink()) {
            problem = "The prepared pack contains a link: " + path;
            return false;
        }
        if (it->is_regular_file())
            for (const char *kind : kinds)
                if (EndsWith(path, kind))
                    out.insert(path);
    }
    if (error)
        problem = "Cannot read the prepared pack in " + dir.u8string() + ": " + error.message();
    return !error;
}

} // namespace

bool Read(const std::string &dir, Pack &pack, std::string &problem)
{
    pack = Pack{};
    const fs::path root = fs::u8path(dir), listPath = root / kList;
    std::error_code error;
    if (!fs::is_regular_file(listPath, error) || fs::is_symlink(listPath, error)) {
        problem = std::string(kList) + " is missing. Copy the whole folder.";
        return false;
    }
    std::string text;
    if (fs::file_size(listPath, error) > kMaxListBytes || error || !ReadFile(listPath, text)) {
        problem = std::string(kList) + " cannot be read.";
        return false;
    }
    const std::string header = kHeader + std::to_string(kVersion) + "\n";
    if (text.compare(0, header.size(), header) != 0) {
        problem = text.compare(0, strlen(kHeader), kHeader) == 0
            ? "It was made for another version of the game. Export it again, or update the game."
            : std::string(kList) + " is not a list of prepared packs.";
        return false;
    }
    // The last line is the checksum of everything above it: a cut or changed list is not used at all.
    const std::string damaged = std::string(kList) + " is damaged. Copy the folder again.";
    const size_t last = text.rfind("\nsha256\t");
    if (last == text.npos ||
        text.substr(last + 1) != "sha256\t" + SceneryIdentity::SHA256(text.data(), last + 1) + "\n") {
        problem = damaged;
        return false;
    }

    Pack found;
    std::set<std::string> seen;
    std::map<std::string, bool> links;
    size_t missing = 0, wrongSize = 0;
    std::string firstMissing, firstWrong;
    for (size_t at = header.size(); at <= last;) {
        const size_t end = text.find('\n', at);
        const std::vector<std::string> columns = SceneryFormat::Split(text.substr(at, end - at), '\t');
        at = end + 1;
        uint64_t number = 0;
        if (columns.size() == 3 && columns[0] == "option") {
            if (FindOption(columns[1]) == nullptr || !Number(columns[2], number) || number > 1) {
                problem = "It sets an option this game does not take from a pack: " + columns[1];
                return false;
            }
            found.options[columns[1]] = (int)number;
            continue;
        }
        if (columns.size() != 4 || columns[0] != "file" || !Number(columns[1], number)) {
            problem = damaged;
            return false;
        }
        const std::string &path = columns[3];
        if (!InsidePack(path) || HasLink(root, path, links)) {
            problem = "It names a file outside itself: " + path;
            return false;
        }
        if (!seen.insert(Lower(path)).second) {
            problem = "It names a file twice: " + path;
            return false;
        }
        const fs::path file = root / fs::u8path(path);
        if (!fs::is_regular_file(file, error)) {
            if (missing++ == 0)
                firstMissing = path;
            continue;
        }
        if (fs::file_size(file, error) != number || error) {
            if (wrongSize++ == 0)
                firstWrong = path;
            continue;
        }
        // Pictures and shapes are checked by size only: hashing them all would hold up every start. The packs' own lists
        // say which file is drawn where, so those must be the very ones that were exported.
        if (EndsWith(path, ".tsv")) {
            std::string bytes;
            if (!ReadFile(file, bytes) || SceneryIdentity::SHA256(bytes.data(), bytes.size()) != columns[2]) {
                problem = path + " is not the one that was exported. Copy the folder again.";
                return false;
            }
            if (path == kSceneryList)
                found.sceneryDir = (root / "scenery").generic_u8string() + "/";
            if (path == kTextureList)
                found.textureDir = (root / "textures").generic_u8string() + "/";
        }
        found.files++;
        found.bytes += number;
    }
    if (missing != 0 || wrongSize != 0) {
        problem = missing != 0 ? "Files are missing: " + std::to_string(missing) + ", for example " + firstMissing
                               : "Files have the wrong size: " + std::to_string(wrongSize) + ", for example " + firstWrong;
        problem += ". Copy the folder again.";
        return false;
    }
    if (found.sceneryDir.empty() && found.textureDir.empty()) {
        problem = "There is no pack in it.";
        return false;
    }
    pack = found;
    return true;
}

bool Write(const std::string &parent, const Source &source, Pack &pack, std::string &problem)
{
    pack = Pack{};
    std::error_code error;
    const fs::path base = fs::u8path(parent), target = base / kFolder, part = base / ".OpenCMR2-Packs.part";
    if (!fs::is_directory(base, error)) {
        problem = "No such folder: " + parent;
        return false;
    }
    if (fs::exists(fs::symlink_status(target, error))) {
        problem = target.u8string() + " is already there. Move or delete it first; nothing was changed.";
        return false;
    }
    std::set<std::string> scenery, textures;
    if (!source.sceneryDir.empty() &&
        !Collect(fs::u8path(source.sceneryDir), {".tsv", ".obj", ".mtl", ".tga"}, scenery, problem))
        return false;
    if (!source.textureDir.empty() && !Collect(fs::u8path(source.textureDir), {".tsv", ".rgba"}, textures, problem))
        return false;
    if (!source.sceneryDir.empty() && !scenery.count("manifest.tsv")) {
        problem = "No scenery pack in " + source.sceneryDir;
        return false;
    }
    if (!source.textureDir.empty() && !textures.count("uprez-textures.tsv")) {
        problem = "Only the textures of --textures uprez can be exported.";
        return false;
    }
    if (scenery.empty() && textures.empty()) {
        problem = "Nothing to export. Choose the packs with --asset-upgrades, or with --trees, --spectators and --textures uprez.";
        return false;
    }

    fs::remove_all(part, error); // left by an export that was interrupted
    std::string list = kHeader + std::to_string(kVersion) + "\n";
    for (const auto &option : source.options)
        list += "option\t" + option.first + "\t" + std::to_string(option.second) + "\n";
    auto save = [&](const std::string &path, const std::string &bytes) {
        const fs::path file = part / fs::u8path(path);
        fs::create_directories(file.parent_path(), error);
        std::ofstream out(file, std::ios::binary);
        out.write(bytes.data(), (std::streamsize)bytes.size());
        out.close();
        if (!out)
            problem = "Cannot write " + file.u8string() + ". Is the disk full?";
        return bool(out);
    };
    auto add = [&](const std::string &from, const char *to, const std::set<std::string> &files) {
        for (const std::string &name : files) {
            std::string bytes;
            if (!ReadFile(fs::u8path(from) / fs::u8path(name), bytes)) {
                problem = "Cannot read " + from + name;
                return false;
            }
            const std::string path = to + name;
            if (source.light && path.compare(0, 14, "scenery/trees/") == 0 && EndsWith(path, ".tga"))
                Shrink(bytes);
            if (!save(path, bytes))
                return false;
            list += "file\t" + std::to_string(bytes.size()) + "\t" +
                    SceneryIdentity::SHA256(bytes.data(), bytes.size()) + "\t" + path + "\n";
        }
        return true;
    };
    bool ok = add(source.sceneryDir, "scenery/", scenery) && add(source.textureDir, "textures/", textures);
    list += "sha256\t" + SceneryIdentity::SHA256(list.data(), list.size()) + "\n";
    // The finished folder must pass the check the device will make before it gets its name.
    ok = ok && save(kList, list) && Read(part.u8string(), pack, problem);
    if (ok) {
        fs::rename(part, target, error);
        if (error)
            problem = "Cannot write " + target.u8string() + ": " + error.message();
        ok = !error;
        pack.sceneryDir.clear(); // they named the unfinished folder
        pack.textureDir.clear();
    }
    if (!ok)
        fs::remove_all(part, error);
    return ok;
}

} // namespace PreparedPacks
