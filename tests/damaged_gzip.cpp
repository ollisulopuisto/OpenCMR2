// The game's own gzip reader (zlib 1.1.3) on damaged streams. Every game file goes through it, whatever its name.
// CVE-2002-0059: a code that needs too large a table freed the code lengths twice.
#include "damaged_file.h"
#include "zlib/zlib.h"
#include <set>

// Bits of a deflate stream, lowest first.
struct Bits {
    Bytes bytes;
    int used = 8;
    void Put(unsigned value, int count)
    {
        for (int i = 0; i < count; i++, used++) {
            if (used == 8) { bytes.push_back(0); used = 0; }
            bytes.back() |= (unsigned char)((value >> i & 1) << used);
        }
    }
};

// A block whose only literal code is fifteen bits long: legal lengths, but the decoding table does not fit.
static Bytes OversizedCode()
{
    Bits b;
    b.Put(1, 1);                                    // last block
    b.Put(2, 2);                                    // codes of its own
    b.Put(0, 5); b.Put(0, 5); b.Put(15, 4);         // 257 literal codes, 1 distance code, 19 length codes
    for (int symbol : { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 })
        b.Put(symbol == 15 || symbol == 18, 3);     // "15" is the bit 0, "18" (a run of zeros) the bit 1
    b.Put(0, 1);                                    // literal 0: fifteen bits
    b.Put(1, 1); b.Put(138 - 11, 7);                // and 257 codes that are not used
    b.Put(1, 1); b.Put(119 - 11, 7);
    for (int i = 0; i < 8; i++) b.Put(0, 8);
    return b.bytes;
}

static std::set<void *> allocated;
static int wrongFrees;
static voidpf Allocate(voidpf, uInt items, uInt size)
{
    void *p = calloc(items, size);
    allocated.insert(p);
    return p;
}
static void Release(voidpf, voidpf p)
{
    if (allocated.erase(p) == 0) wrongFrees++;
    else free(p);
}

int main()
{
    DamagedFiles files;
    Bytes stream = OversizedCode();
    Byte out[64];
    z_stream z = {};
    z.zalloc = Allocate;
    z.zfree = Release;
    z.next_in = stream.data();
    z.avail_in = (uInt)stream.size();
    z.next_out = out;
    z.avail_out = sizeof(out);
    REQUIRE(inflateInit2(&z, -MAX_WBITS) == Z_OK);
    REQUIRE(inflate(&z, Z_NO_FLUSH) == Z_DATA_ERROR);
    REQUIRE(inflateEnd(&z) == Z_OK);
    REQUIRE(wrongFrees == 0 && allocated.empty());

    // The same through the game's file loader.
    Bytes gzip = { 0x1f, 0x8b, 8, 0, 0, 0, 0, 0, 0, 3 };
    gzip.insert(gzip.end(), stream.begin(), stream.end());
    REQUIRE(files.Load("stage.bfl", gzip) != NULL);     // no CMPR archive in it: read as it is

    // An archive as the game's are, packed by the game's own writer, then damaged a byte at a time.
    Bytes text;
    for (int i = 0; i < 3000; i++) text.push_back((unsigned char)("the quick brown fox "[i % 20] + (i * i >> 9 & 7)));
    const Bytes contents = ArchiveOf({ { "text.txt", text } }), packed = Packed(contents);
    const std::filesystem::path path = files.NewDirectory() / "a.bfl";
    gzFile writer = gzopen(path.string().c_str(), "wb9");
    REQUIRE(writer != NULL && gzwrite(writer, (voidp)packed.data(), (unsigned)packed.size()) == (int)packed.size());
    REQUIRE(gzclose(writer) == Z_OK);
    std::ifstream reader(path, std::ios::binary);
    const Bytes good((std::istreambuf_iterator<char>(reader)), std::istreambuf_iterator<char>());
    REQUIRE(good.size() < packed.size() && good[0] == 0x1f);
    char name[] = "a.bfl";
    void *data = CFileBuffer::GetGenericFileBuffer(name, TRUE);
    REQUIRE(data != NULL && CFileBuffer::BytesLeft(data) == contents.size() && memcmp(data, contents.data(), contents.size()) == 0);
    CFileBuffer::FreeGenericFileBuffer(data);
    int refused = 0;
    uint32_t random = 1;
    for (size_t i = 0; i < 3000; i++) {
        Bytes damaged = good;
        random = random * 1664525 + 1013904223;
        damaged[10 + i % (good.size() - 10)] ^= (unsigned char)(1 + (random >> 24) % 255);
        if (i % 3 == 0) damaged.resize(damaged.size() - (random >> 16) % 64);
        DamagedFiles::Save(path, damaged);
        data = CFileBuffer::GetGenericFileBuffer(name, TRUE);
        if (data == NULL) refused++;
        else CFileBuffer::FreeGenericFileBuffer(data);
    }
    REQUIRE(refused > 1000);
    printf("damaged gzip: %d of 3000 refused, none freed anything twice\n", refused);
    return 0;
}
