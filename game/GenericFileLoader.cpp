#include "SceneryPack.h"
#include "GenericFileLoader.h"
#include "FileBuffer.h"
#include "port/sys.h"
#include <string.h>

GenericFile CGenericFileLoader::m_genericFile;
DWORD CGenericFileLoader::m_fileSize;

// FUNCTION: CMR2 0x004a9d70
bool CGenericFileLoader::LoadIntoFileRecord(GenericFile *file, char *fileName)
{
    file->didFileLoad = FALSE;
    if (ReadIntoFileRecord(fileName, file) != FALSE)
        return file->didFileLoad = TRUE;

    return false;
}

// FUNCTION: CMR2 0x004a9c30
bool CGenericFileLoader::ReadIntoFileRecord(char *fileName, GenericFile *param_2)
{
    param_2->buffer = CFileBuffer::GetGenericFileBuffer(fileName, 0);
    if (param_2->buffer != NULL)
    {
        param_2->fileSize = GetGenericFileSize();
        SceneryPack_RegisterArchive(param_2, fileName);
        return true;
    }

    param_2->fileSize = 0;
    return false;
}

// FUNCTION: CMR2 0x004aa590
int CGenericFileLoader::GetGenericFileSize(void)
{
    return m_fileSize;
}

// FUNCTION: CMR2 0x004d21a0
GenericFile* CGenericFileLoader::GetGenericFile(void) {
    return &m_genericFile;
}

// Directory entry of an archive file: the directory starts at the offset in
// the file's last four bytes and runs up to them.
struct ArchiveEntry {
    DWORD id;
    int offset;             // 0x4 of the file data from the archive start
    DWORD nameLength;       // 0x8 of the name that follows, padded to 4 bytes
};

// FUNCTION: CMR2 0x004a9c70
// PORT: the directory and its entries are checked against the archive's size;
// the original trusted them (a long name overran its copy on the stack).
void *CGenericFileLoader::FindFileInArchive(GenericFile *pFile, char *name, DWORD *pId)
{
    BYTE *pArchive = (BYTE *)pFile->buffer;
    ArchiveEntry entry;
    DWORD start;
    size_t nameLength;
    size_t end;
    size_t at;

    _strlwr(name);
    if (pArchive == NULL || pFile->fileSize < sizeof(start))
        return NULL;
    end = pFile->fileSize - sizeof(start);
    memcpy(&start, pArchive + end, sizeof(start));
    nameLength = strlen(name);
    for (at = start; at < end && end - at >= sizeof(entry); at += ((size_t)entry.nameLength + 3) & ~(size_t)3) {
        memcpy(&entry, pArchive + at, sizeof(entry));
        at += sizeof(entry);
        if (entry.nameLength > end - at)
            break;
        if (pId != NULL)
            *pId = entry.id;
        // a name may be stored with its terminator
        if (entry.nameLength < nameLength || memcmp(pArchive + at, name, nameLength) != 0 ||
            (entry.nameLength > nameLength && pArchive[at + nameLength] != 0))
            continue;
        // the id is the size of the file
        if (entry.offset < 0 || (size_t)entry.offset > pFile->fileSize ||
            entry.id > pFile->fileSize - (size_t)entry.offset) {
            Sys_Log("archive: %s lies outside its archive", name);
            return NULL;
        }
        return pArchive + entry.offset;
    }
    return NULL;
}

// FUNCTION: CMR2 0x004a9da0
// PORT: a name that does not fit gives an empty one, which no archive holds.
void CGenericFileLoader::GetFileNameFromPath(char *path, char *out, size_t outSize)
{
    char *pName;
    char *pSlash;

    pName = strrchr(path, '/');
    if (pName == NULL) {
        pSlash = strrchr(path, '\\');
        if (pSlash == NULL)
            pSlash = path;
        else
            pSlash++;
        pName = pSlash;
    }
    if (strlen(pName) < outSize)
        strcpy(out, pName);
    else
        *out = '\0';
}

// match 75%: below the 90% bar; kept as FUNCTION on purpose so reccmp measures it (see CONVENCIONES)
// FUNCTION: CMR2 0x004a9f90
BYTE *CGenericFileLoader::StrUpperPolish(BYTE *str)
{
    BYTE *p;
    char c;

    c = *str;
    p = str;
    while (c != 0) {
        if ((c >= 'a' && c <= 'z') || (c >= (char)0xE0 && c <= (char)0xFF))
            *p = c - 0x20;
        switch (c) {
        case -0x5d: *p = 0x7e; break;
        case -0x57: *p = 0x24; break;
        case -0x52: *p = 0x2a; break;
        case -0x4f: *p = 0x7c; break;
        case -0x44: *p = 0xf7; break;
        case -0xd: *p = 0xd3; break;
        case -0x43: *p = 0x7b; break;
        case -0x42: *p = 0x7d; break;
        case -0x29: *p = 0x99; break;
        }
        p++;
        c = *p;
    }
    return str;
}

// FUNCTION: CMR2 0x004aa090
char *CGenericFileLoader::StrLowerPolish(char *str)
{
    char *p;
    char c;

    c = *str;
    p = str;
    while (c != '\0') {
        if ((c >= 'A' && c <= 'Z') || (c >= (char)0xC0 && c <= (char)0xDF))
            *p = c + ' ';
        switch (c) {
        case '~': *p = -0x5d; break;
        case '$': *p = -0x57; break;
        case '*': *p = -0x52; break;
        case '|': *p = -0x4f; break;
        case -9: *p = -0x44; break;
        case -0x2d: *p = -0xd; break;
        case '{': *p = -0x43; break;
        case '}': *p = -0x42; break;
        case -0x67: *p = -0x29; break;
        }
        p++;
        c = *p;
    }
    return str;
}

// Looks a path up inside the archive held by pFile; *pFound is set to 1
// when it was found there. bSkipArchive forces a miss.
// FUNCTION: CMR2 0x004a9df0
void *CGenericFileLoader::FindFile(GenericFile *pFile, char *pPath, BYTE *pFound, DWORD *pId, BYTE bSkipArchive)
{
    void *pResult;
    char name[64];

    if (pFound != NULL)
        *pFound = 0;
    if (pFile != NULL && pFile->didFileLoad != 0 && bSkipArchive == 0) {
        GetFileNameFromPath(pPath, name, sizeof(name));
        pResult = FindFileInArchive(pFile, name, pId);
        if (pResult != NULL) {
            if (pFound != NULL)
                *pFound = 1;
            return pResult;
        }
    }
    if (pId != NULL)
        *pId = 0;
    return NULL;
}
