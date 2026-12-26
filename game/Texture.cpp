#include "France1Textures.h"
#include <stdio.h>
#include <string.h>
#include "Texture.h"
#include "SceneryPack.h"
#include "Graphics.h"

// GLOBAL: CMR2 0x00520c98
char g_ddsSuffix[] = ".dds";
// GLOBAL: CMR2 0x00519484
char g_tgaSuffix[] = ".tga";
extern char g_emptyString[4];

// Replaces the extension of the file name part of path with the empty string.
// match 86%: below the 90% bar; kept as FUNCTION on purpose so reccmp measures it (see CONVENCIONES)
// FUNCTION: CMR2 0x004a9f50
// PORT: with the size of pOut; false when the name and a new extension do not
// fit. Names come from model files.
bool Texture_GetPathStem(char *pOut, size_t outSize, char *path)
{
    char *pSlash = strrchr(path, '\\');
    char *pName = pSlash != NULL ? pSlash + 1 : path;
    char *pDot = strrchr(pName, '.');
    size_t length = pDot != NULL ? (size_t)(pDot - pName) : strlen(pName);

    if (length + sizeof(".dds") > outSize)
        return false;
    memcpy(pOut, pName, length);
    pOut[length] = '\0';
    return true;
}

// Finds a texture in the archive pFile (as .dds, then .tga) and creates it,
// or falls back to loading it from disk by name.
// match 78%: below the 90% bar; kept as FUNCTION on purpose so reccmp measures it (see CONVENCIONES)
// FUNCTION: CMR2 0x004a9e60
Texture* CTexture::FindLoadTexture(GenericFile* pFile, char* textureName, bool *didLoadTexture, DWORD *pSize, bool param5, unsigned int flag) {
    char name[64];
    void *pData;
    Texture *pTexture;
    DWORD sourceSize=0;

    if (didLoadTexture != NULL)
        *didLoadTexture = false;
    if (pFile != NULL && pFile->didFileLoad && !param5 && Texture_GetPathStem(name, sizeof(name), textureName)) {
        sprintf(name + strlen(name), "%s", g_ddsSuffix);
        pData = CGenericFileLoader::FindFileInArchive(pFile, name, &sourceSize);
        if (pData == NULL) {
            sprintf(name + strlen(name) - 4, "%s", g_tgaSuffix);
            pData = CGenericFileLoader::FindFileInArchive(pFile, name, &sourceSize);
        }
        if (pData != NULL) {
            if (didLoadTexture != NULL)
                *didLoadTexture = true;
            pTexture = CGraphics::CreateTextureFromImageData(textureName, pData, flag);
            if(pSize)*pSize=sourceSize;
            if (pTexture == NULL)   // PORT: all 2048 are in use
                return NULL;
            pTexture->pArchive = pFile;
            SceneryPack_RegisterSource(pTexture,pData,sourceSize);
            France1Textures_Apply(pTexture,pData,sourceSize);
            return pTexture;
        }
    }
    return CGraphics::LoadDDSThenTGATexture(textureName, flag);
}
