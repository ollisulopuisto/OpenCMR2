// Files for the tests that feed the game's readers damaged or hostile data. Everything is synthetic.
#pragma once
#include "port/types.h"
#include "platform/testing.h"
#include "port/sys.h"
#include "FileBuffer.h"
#include "GenericFileLoader.h"
#include <SDL3/SDL.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

#define REQUIRE(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); exit(1); } } while (0)

typedef std::vector<unsigned char> Bytes;

inline void Put32(Bytes &b, uint32_t v) { for (int i = 0; i < 4; i++) b.push_back((unsigned char)(v >> (8 * i))); }
inline void Set32(Bytes &b, size_t at, uint32_t v) { for (int i = 0; i < 4; i++) b.at(at + i) = (unsigned char)(v >> (8 * i)); }
inline void Set16(Bytes &b, size_t at, unsigned v) { b.at(at) = (unsigned char)v; b.at(at + 1) = (unsigned char)(v >> 8); }

// The contents of an archive: the files, then the directory (size, offset, name length, name padded to four), then
// the directory's offset.
inline Bytes ArchiveOf(const std::vector<std::pair<std::string, Bytes>> &files)
{
    Bytes out, directory;
    for (const auto &file : files) {
        Put32(directory, (uint32_t)file.second.size());
        Put32(directory, (uint32_t)out.size());
        Put32(directory, (uint32_t)file.first.size());
        directory.insert(directory.end(), file.first.begin(), file.first.end());
        while (directory.size() % 4) directory.push_back(0);
        out.insert(out.end(), file.second.begin(), file.second.end());
        while (out.size() % 4) out.push_back(0);
    }
    const uint32_t start = (uint32_t)out.size();
    out.insert(out.end(), directory.begin(), directory.end());
    Put32(out, start);
    return out;
}

// The archive as a file: the CMPR header and the size.
inline Bytes Packed(const Bytes &contents)
{
    Bytes out = { 'C', 'M', 'P', 'R' };
    Put32(out, (uint32_t)contents.size());
    out.insert(out.end(), contents.begin(), contents.end());
    return out;
}

// Writes files into a temporary user directory and loads them as the game does.
class DamagedFiles {
public:
    DamagedFiles()
    {
        root = std::filesystem::temp_directory_path() / ("opencmr2-damaged-" + std::to_string(SDL_GetPerformanceCounter()));
        NewDirectory();
    }
    ~DamagedFiles()
    {
        std::error_code ignored;
        std::filesystem::remove_all(root, ignored);
    }
    // An empty user directory: the game remembers the listings of those it has seen.
    std::filesystem::path NewDirectory()
    {
        const std::filesystem::path directory = root / std::to_string(++count);
        std::filesystem::create_directories(directory);
        Platform_SetTestUserDir((directory.u8string() + "/").c_str());
        return directory;
    }
    static void Save(const std::filesystem::path &path, const Bytes &bytes)
    {
        std::filesystem::create_directories(path.parent_path());
        std::ofstream file(path, std::ios::binary);
        file.write((const char *)bytes.data(), (std::streamsize)bytes.size());
        REQUIRE(bool(file));
    }
    void *Load(const std::string &name, const Bytes &bytes)
    {
        std::string path = name;
        Save(NewDirectory() / name, bytes);
        return CFileBuffer::GetGenericFileBuffer(&path[0], TRUE);
    }
    GenericFile Archive(const Bytes &contents)
    {
        GenericFile file = {};
        file.buffer = Load("archive.bfl", Packed(contents));
        file.fileSize = CGenericFileLoader::GetGenericFileSize();
        file.didFileLoad = file.buffer != NULL;
        return file;
    }
    std::filesystem::path root;

private:
    int count = 0;
};
