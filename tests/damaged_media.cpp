// Textures, sounds, fonts and texts that lie about their size, through the game's own readers. In an archive the
// data goes on after the file, so a reader that trusts the file reads (or, for DDS, writes) past its end.
#include "damaged_file.h"
#include "Font.h"
#include "Frontend.h"
#include "GameInfo.h"
#include "Graphics.h"
#include "InstallInfo.h"
#include "Sound.h"
#include "Texture.h"
#include "port/audio.h"

extern BOOL Sound_LoadWave(char *, BYTE, GenericFile *);
extern int g_unk0x005a2844;
extern AudioBuffer *g_soundBuffers[200];
extern int Sound_GetLoadedSampleCount();
extern void FrontendCredits_LoadText(char);
extern int FrontendCredits_GetEntryCount();
extern void *FrontendCredits_GetNameTable();
extern bool FrontendCredits_ReleaseText();

extern bool Texture_GetPathStem(char *, size_t, char *);

static D3DTextureManager manager;
struct GraphicsTestAccess {
    static void Use()
    {
        static TextureFormat rgb = { GFX_FORMAT_BGRX8 }, rgba = { GFX_FORMAT_BGRA8 };
        manager.textureInfo1 = &rgb;
        manager.textureInfo2 = &rgba;
        CGraphics::m_pTextureManager = &manager;
    }
    static void Clear()
    {
        memset(manager.textureBuffer, 0, sizeof(manager.textureBuffer));
        CGraphics::m_textureCount = 0;
    }
};

static Texture *LoadTexture(DamagedFiles &files, const char *name, const Bytes &image)
{
    static GenericFile archive;
    GraphicsTestAccess::Clear();
    archive = files.Archive(ArchiveOf({ { name, image } }));
    char path[] = "Textures\\pic.tga";
    bool found = false;
    Texture *texture = CTexture::FindLoadTexture(&archive, path, &found, NULL, false, 0);
    REQUIRE(found && texture != NULL && texture->pSurface != NULL && texture->pArchive == &archive);
    return texture;
}

static Bytes Tga(unsigned width, unsigned height, size_t pixels)
{
    Bytes image(18, 0);
    image[2] = 2;
    image[16] = 24;
    Set16(image, 12, width);
    Set16(image, 14, height);
    image.resize(18 + pixels * 3, 0x40);
    return image;
}

static Bytes Dds(uint32_t width, uint32_t height, uint32_t linear, const char *code, size_t data)
{
    Bytes image(128, 0);
    memcpy(image.data(), "DDS ", 4);
    Set32(image, 4, 124);
    Set32(image, 8, 0x80000);
    Set32(image, 12, height);
    Set32(image, 16, width);
    Set32(image, 20, linear);
    memcpy(&image[84], code, 4);
    image.resize(128 + data, 0x55);
    return image;
}

static void Textures(DamagedFiles &files)
{
    // The name in a model file, which goes into 64 bytes with an extension.
    char stem[65];
    for (size_t n = 1; n < 300; n++) {
        std::string path = "Textures\\" + std::string(n, 'n') + ".tga";
        memset(stem, '#', sizeof(stem));
        REQUIRE(Texture_GetPathStem(stem, 64, &path[0]) == (n <= 59) && stem[64] == '#');
        if (n <= 59) REQUIRE(std::string(stem) == std::string(n, 'n'));
    }
    Texture *texture = LoadTexture(files, "pic.tga", Tga(8, 16, 128));
    REQUIRE(texture->width == 8 && texture->height == 16);
    texture = LoadTexture(files, "pic.dds", Dds(16, 8, 128, "DXT5", 128));
    REQUIRE(texture->width == 16 && texture->height == 8);
    // A size larger than the texture is cut to it: it used to be written past the texture.
    texture = LoadTexture(files, "pic.dds", Dds(8, 8, 64 << 20, "DXT1", 64 << 20));
    REQUIRE(texture->width == 8 && texture->height == 8);

    // Everything else becomes the small grey image.
    std::vector<std::pair<const char *, Bytes>> bad = {
        { "pic.tga", Tga(4096, 4096, 16) }, { "pic.tga", Tga(0, 0, 16) }, { "pic.tga", Tga(65535, 65535, 4) },
        { "pic.tga", Bytes(5, 2) }, { "pic.tga", Bytes() },
        { "pic.dds", Dds(1024, 1024, 1048576, "DXT5", 64) }, { "pic.dds", Dds(0x80000000u, 4, 16, "DXT1", 16) },
        { "pic.dds", Dds(0, 0, 0, "DXT1", 16) }, { "pic.dds", Dds(16384, 16384, 0, "DXT5", 16) },
        { "pic.dds", Bytes({ 'D', 'D', 'S', ' ' }) },
    };
    Bytes wide = Dds(4, 4, 0, "\0\0\0\0", 4096);
    Set32(wide, 8, 0);
    Set32(wide, 88, 512);       // bits per pixel: rows of 256 bytes into rows of 16
    bad.push_back({ "pic.dds", wide });
    Bytes runs = Tga(8, 8, 64);
    runs[2] = 10;               // a run-length image, which the game cannot read
    bad.push_back({ "pic.tga", runs });
    for (const auto &image : bad) {
        texture = LoadTexture(files, image.first, image.second);
        REQUIRE(texture->width == 4 && texture->height == 4);
    }
}

static void Sounds(DamagedFiles &files)
{
    g_unk0x005a2844 = 1;
    Bytes wave(44, 0);
    memcpy(&wave[0], "RIFF", 4);
    memcpy(&wave[8], "WAVEfmt ", 8);
    Set16(wave, 20, 1); Set16(wave, 22, 1);
    Set32(wave, 24, 22050);
    Set16(wave, 34, 16);
    memcpy(&wave[36], "data", 4);
    Set32(wave, 40, 100);
    wave.resize(144, 7);
    char name[] = "sounds\\a.wav";
    AudioBuffer *&slot = g_soundBuffers[Sound_GetLoadedSampleCount()];
    auto size = [&] {
        void *a, *b; DWORD na, nb;
        REQUIRE(slot != NULL && Audio_LockBuffer(slot, 0, 0xffffffff, &a, &na, &b, &nb));
        return na;
    };
    GenericFile archive = files.Archive(ArchiveOf({ { "a.wav", wave } }));
    REQUIRE(Sound_LoadWave(name, 0, &archive) && size() == 100);
    Set32(wave, 40, 0x7000000);
    archive = files.Archive(ArchiveOf({ { "a.wav", wave } }));
    slot = NULL;
    REQUIRE(Sound_LoadWave(name, 0, &archive) && size() == archive.fileSize - 44);
    Bytes shortWave = Packed(Bytes());
    archive = files.Archive(ArchiveOf({ { "a.wav", Bytes(wave.begin(), wave.begin() + 12) } }));
    REQUIRE(archive.fileSize < 44 && !Sound_LoadWave(name, 0, &archive));

    // Streamed sounds: a chunk whose size wraps around the position made the search for the next one endless.
    Bytes stream = { 'R', 'I', 'F', 'F' };
    Put32(stream, 100);
    for (char c : std::string("WAVEjunk")) stream.push_back((unsigned char)c);
    Put32(stream, 0xfffffff8u);
    stream.resize(108, 0);
    DamagedFiles::Save(files.NewDirectory() / "s.wav", stream);
    SysFile *file = Sys_OpenFile("s.wav", SYS_FILE_READ);
    WaveChunk riff;
    AudioWaveFormat *format = NULL;
    REQUIRE(file != NULL && ReadMMIO(file, &riff, &format) < 0 && format == NULL);
    Sys_CloseFile(file);
}

static Bytes FontOf(uint32_t glyphs, size_t stored)
{
    Bytes font(24 + 512 + stored * 16, 0);
    Set32(font, 4, glyphs);
    Set32(font, 8, 12);
    for (int i = 0; i < 256; i++) Set16(font, 24 + i * 2, 0xffff);
    for (size_t g = 0; g < stored; g++) {
        Set16(font, 24 + ('a' + g) * 2, (unsigned)g);
        Set16(font, 536 + g * 16 + 4, 3);           // 3 by 5
        Set16(font, 536 + g * 16 + 6, 5);
    }
    return font;
}

static void Fonts(DamagedFiles &files)
{
    REQUIRE(Font_InitTable(1) != -1);
    static GenericFile archive;
    char name[] = "f";
    auto load = [&](const Bytes &font) {
        GraphicsTestAccess::Clear();
        g_fonts[0] = FontSlot();
        archive = files.Archive(ArchiveOf({ { "f.tga", Tga(512, 16, 512 * 16) }, { "f.pcf", font } }));
        Font_Load(name, &archive, 0);
        return g_fonts[0].loaded != 0;
    };
    BYTE text[] = "abzb";
    REQUIRE(load(FontOf(2, 2)) && Font_GetTextWidth(0, text) == 9);
    REQUIRE(!load(FontOf(0x10000000, 2)) && !load(FontOf(0x7fffffff, 2)) && !load(FontOf(50, 2)) && !load(Bytes(20, 1)));
    // A character that points at a glyph there is not, and pairs outside the file: neither is used.
    Bytes font = FontOf(2, 2);
    Set16(font, 24 + 'z' * 2, 2);
    Set16(font, 24 + 'y' * 2, 0x8000);
    font[536 + 9] = 205;
    Set32(font, 536 + 12, 0xcdcdcdcdu);
    REQUIRE(load(font) && g_fonts[0].pCharMap['z'] == -1 && g_fonts[0].pCharMap['y'] == -1);
    REQUIRE(g_fonts[0].pGlyphs[0].kernCount == 0 && Font_GetTextWidth(0, text) == 9);
    // Glyphs outside the texture, near and far: drawn as nothing.
    font = FontOf(4, 4);
    const int places[4][4] = { { -2, -2, 5, 5 }, { 510, 14, 6, 6 }, { 30000, 30000, 8, 8 }, { 0, 0, 32000, 32000 } };
    for (int g = 0; g < 4; g++) {
        for (int k = 0; k < 4; k++) Set16(font, 536 + g * 16 + k * 2, (unsigned)places[g][k] & 0xffff);
    }
    REQUIRE(load(font));
}

static void Texts(DamagedFiles &files)
{
    auto build = [&](const std::string &text, int count) {
        static GenericFile archive;
        archive = files.Archive(ArchiveOf({ { "t.txt", Bytes(text.begin(), text.end()) }, { "next.txt", Bytes(8, 'N') } }));
        char name[] = "t.txt", next[] = "next.txt";
        DWORD size = 0;
        BYTE *pFile = (BYTE *)CGenericFileLoader::FindFile(&archive, name, NULL, &size, 0);
        CFrontend::BuildLocalizedTextStringTable(1, count, &pFile, &size);
        BYTE *pNext = (BYTE *)CGenericFileLoader::FindFile(&archive, next, NULL, &size, 0);
        REQUIRE(pNext != NULL && memcmp(pNext, "NNNNNNNN", 8) == 0);     // the file after it is left alone
    };
    build("one\r\n\r\ntwo\r\nthree\r\n", 3);
    REQUIRE(!strcmp(CFrontend::GetTextString(0), "one") && !strcmp(CFrontend::GetTextString(1), "two") && !strcmp(CFrontend::GetTextString(2), "three"));
    // A translation with fewer lines than the game has texts.
    build("one\r\ntwo\r\n", 40);
    REQUIRE(!strcmp(CFrontend::GetTextString(1), "two"));
    for (int i = 2; i < 40; i++) REQUIRE(*CFrontend::GetTextString(i) == 0);
    // and one that ends within a line, right where the next file begins
    build("one\r\nfour", 3);
    REQUIRE(!strncmp(CFrontend::GetTextString(1), "fou", 3) && strlen(CFrontend::GetTextString(1)) <= 4 && *CFrontend::GetTextString(2) == 0);
    build("one\r\nfou", 3);
    REQUIRE(!strncmp(CFrontend::GetTextString(1), "fo", 2) && strlen(CFrontend::GetTextString(1)) <= 3 && *CFrontend::GetTextString(2) == 0);
    build("", 3);
    REQUIRE(*CFrontend::GetTextString(0) == 0);

    // The credits: a name of any length, and quotes that do not pair up.
    auto credits = [&](const std::string &text) {
        const std::filesystem::path folder = files.NewDirectory();
        CFrontend::m_stringDest[0] = 0;
        FrontendCredits_LoadText(0);    // writes the path it looks for
        FrontendCredits_ReleaseText();
        std::string path = CFrontend::m_stringDest;
        for (char &c : path) if (c == '\\') c = '/';
        files.NewDirectory();
        const std::filesystem::path used = files.NewDirectory();
        (void)folder;
        DamagedFiles::Save(used / std::filesystem::path(path).relative_path(), Bytes(text.begin(), text.end()));
        FrontendCredits_LoadText(0);
        return FrontendCredits_GetEntryCount();
    };
    const std::string longName(5000, 'x');
    REQUIRE(credits("\"" + longName + "\" \"" + longName + "\"\r\n\"b\" \"c\"") == 2);
    char **names = (char **)FrontendCredits_GetNameTable();
    REQUIRE(longName == names[0] && longName == names[1] && !strcmp(names[2], "b") && !strcmp(names[3], "c"));
    FrontendCredits_ReleaseText();
    REQUIRE(credits("\"role\" \"name") == 0);
    FrontendCredits_ReleaseText();
    std::string cut = "\"a\" \"b\"";
    cut += '\0';
    cut += "\"c\" \"d\"";
    REQUIRE(credits(cut) == 1);
    FrontendCredits_ReleaseText();
}

int main()
{
    DamagedFiles files;
    GraphicsTestAccess::Use();
    Textures(files);
    Sounds(files);
    Fonts(files);
    Texts(files);
    puts("damaged media: textures, sounds, fonts and texts stay within their files");
    return 0;
}
