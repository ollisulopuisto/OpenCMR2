#ifndef CMR2_STAGE_FILES_H
#define CMR2_STAGE_FILES_H

// PORT: checks of a stage's data files before their contents are used. The
// original believed every count and index in them. Each returns what is wrong
// in data of size bytes, NULL when nothing is; none changes the data. All of
// the original's 188 stage archives pass.

#include <stddef.h>
#include <windows.h>

// .hpc: the ground collision mesh and its quadtree.
const char *StageFile_FindCollisionFault(const BYTE *pData, size_t size);
// .ai0-.ai2: the routes and networks of the computer cars, for a route of
// nodes nodes (.cat).
const char *StageFile_FindAIFault(const BYTE *pData, size_t size, int nodes);
// .tre: the baked shadows.
const char *StageFile_FindShadowFault(const BYTE *pData, size_t size);
// .cat with the co-driver's calls (.cod) that its nodes name.
const char *StageFile_FindCallFault(const BYTE *pRoute, int nodes, const BYTE *pCalls, size_t size);

// Ends the game with a message when fault is not NULL: a stage cannot be
// driven without this file.
void StageFile_Require(const char *name, const char *fault);

#endif
