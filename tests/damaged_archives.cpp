// Archives (.bfl) that are cut short or whose directory lies. Real loader; a wrong answer or a crash fails.
#include "damaged_file.h"

static void *Find(GenericFile &archive, const char *name, DWORD *size = NULL)
{
    std::string path = std::string("Textures\\") + name;
    BYTE found = 9;
    void *data = CGenericFileLoader::FindFile(&archive, &path[0], &found, size, 0);
    REQUIRE(found == (data != NULL));
    return data;
}

int main()
{
    DamagedFiles files;
    const Bytes hello = { 'h', 'e', 'l', 'l', 'o' }, bye = { 'b', 'y', 'e', '!' };
    const Bytes good = ArchiveOf({ { "one.txt", hello }, { "two.dds", bye } });
    const size_t directory = good.size() - 4 - 2 * 20;

    // An intact one: every file, its size, the case of the name, and what is not in it.
    GenericFile archive = files.Archive(good);
    REQUIRE(archive.didFileLoad && archive.fileSize == good.size());
    DWORD size = 0;
    void *data = Find(archive, "ONE.txt", &size);
    REQUIRE(data != NULL && size == 5 && memcmp(data, "hello", 5) == 0);
    REQUIRE(CFileBuffer::BytesLeft(data) == good.size() && CFileBuffer::Holds(data, good.size()));
    data = Find(archive, "two.dds", &size);
    REQUIRE(data != NULL && size == 4 && memcmp(data, "bye!", 4) == 0);
    REQUIRE(CFileBuffer::BytesLeft(data) == good.size() - 8 && !CFileBuffer::Holds(data, good.size() - 7));
    REQUIRE(Find(archive, "two.tga", &size) == NULL && size == 0);
    REQUIRE(Find(archive, "two") == NULL && Find(archive, "one.txt2") == NULL);
    REQUIRE(CFileBuffer::BytesLeft(&size) == SIZE_MAX);
    // the file ends in zeros that are not counted
    REQUIRE(((BYTE *)archive.buffer)[good.size()] == 0);
    CFileBuffer::FreeGenericFileBuffer(archive.buffer);
    REQUIRE(CFileBuffer::BytesLeft(archive.buffer) == SIZE_MAX);

    // A name stored with its terminator is the same name.
    archive = files.Archive(ArchiveOf({ { std::string("one.txt\0x", 9), hello } }));
    REQUIRE(Find(archive, "one.txt") != NULL);

    // A name longer than any path: was copied to a 260-byte array on the stack.
    archive = files.Archive(ArchiveOf({ { std::string(200000, 'a'), hello }, { "two.dds", bye } }));
    REQUIRE(Find(archive, "two.dds") != NULL);
    // and one looked up that does not fit the 64 bytes the lookup has
    REQUIRE(Find(archive, std::string(3000, 'a').c_str()) == NULL);

    // Lying entries: a size, an offset and a name length outside the archive, and a directory that starts outside it.
    for (uint32_t bad : { 0x7fffffffu, 0x80000000u, 0xfffffff0u, 0xffffffffu, (uint32_t)good.size() + 1 }) {
        Bytes damaged = good;
        Set32(damaged, directory, bad);
        archive = files.Archive(damaged);
        REQUIRE(Find(archive, "one.txt") == NULL && Find(archive, "two.dds") != NULL);
        damaged = good;
        Set32(damaged, directory + 4, bad);
        archive = files.Archive(damaged);
        REQUIRE(Find(archive, "one.txt") == NULL && Find(archive, "two.dds") != NULL);
        damaged = good;
        Set32(damaged, directory + 8, bad);
        archive = files.Archive(damaged);
        REQUIRE(Find(archive, "one.txt") == NULL && Find(archive, "two.dds") == NULL);
        damaged = good;
        Set32(damaged, damaged.size() - 4, bad);
        archive = files.Archive(damaged);
        REQUIRE(Find(archive, "one.txt") == NULL && Find(archive, "two.dds") == NULL);
    }
    // Too small to hold a directory at all.
    for (size_t n = 0; n < 8; n++) {
        archive = files.Archive(Bytes(n, 0));
        REQUIRE(archive.didFileLoad && archive.fileSize == n && Find(archive, "one.txt") == NULL);
    }

    // Cut short, or claiming more than it has: refused, with the file named for the message, not read as zeros.
    Bytes packed = Packed(good);
    for (size_t n = 8; n < packed.size(); n++) {
        REQUIRE(files.Load("cut.bfl", Bytes(packed.begin(), packed.begin() + n)) == NULL);
        REQUIRE(CGenericFileLoader::GetGenericFileSize() == 0);
        REQUIRE(std::string(Sys_GetLastMissingFile()).find("cut.bfl") != std::string::npos);
    }
    for (uint32_t claim : { (uint32_t)good.size() + 1, 0x40000000u, 0x7fffffffu, 0xfffffffeu, 0xffffffffu }) {
        Set32(packed, 4, claim);
        REQUIRE(files.Load("huge.bfl", packed) == NULL);
    }
    // One that is not an archive is read as it is, also when it is empty.
    data = files.Load("plain.txt", hello);
    REQUIRE(data != NULL && CFileBuffer::BytesLeft(data) == 5 && strcmp((char *)data, "hello") == 0);
    data = files.Load("empty.txt", Bytes());
    REQUIRE(data != NULL && CFileBuffer::BytesLeft(data) == 0 && *(char *)data == 0);
    puts("damaged archives: refused without reading outside them");
    return 0;
}
