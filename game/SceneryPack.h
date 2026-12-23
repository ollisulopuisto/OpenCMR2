#ifndef OPENCMR2_SCENERY_PACK_H
#define OPENCMR2_SCENERY_PACK_H
struct StageObject;
struct GenericFile;
struct Texture;
struct Mesh;struct MeshPart;
bool SceneryPack_DrawFixedPart(Mesh*,MeshPart*);
// The generic strip body behind a card the game has just drawn itself (DrawFixedPart returned false).
void SceneryPack_DrawBehindPart(Mesh*,MeshPart*);
void SceneryPack_RegisterSource(Texture *texture, const void *bytes, unsigned size);
// Visual-only overrides. Original meshes/collision records remain untouched.
void SceneryPack_RegisterArchive(GenericFile *archive, const char *path);
bool SceneryPack_Draw(StageObject *object, const float *billboardMatrix);
// OpenCMR2: between Begin and End, wind-animated tree draws are queued and their vertex math runs on worker
// threads; recording still happens on the calling thread in draw order. Call FlushBatch before any other
// draw that records, so order is kept. video.tree_threads=1 turns the workers off.
// eye: camera position in world units; pass null to disable distance effects.
// Batch callers must supply it so the tree wind distance falloff does not
// depend on game globals (tests link SceneryPack.cpp standalone).
void SceneryPack_BeginBatch(const float *eye, const void *eyeKey);
void SceneryPack_BeginBatch(void);
void SceneryPack_FlushBatch(void);
void SceneryPack_EndBatch(void);
void SceneryPack_Clear();
// The stage's own files, before the first draw: temp.c3d as it will be drawn (rounded or not) and temp.sht.
// Only read, and only while a 3D strip option is on: where strips end and where the ground is behind them
// (StripSite.h). Without it the bodies stay plain boxes.
void SceneryPack_SetStripStage(const void *scene, size_t sceneSize, const void *scenery, size_t scenerySize);
// OpenCMR2: the six faces of one car reflection cube render (Graphics_RenderNodeCubeMapFaces) draw in
// one frame, and nothing between Begin and End changes the stage's vertex colours, the pack clock or
// the options. A fixed part's relief vertices (FixedStrip, the Greece1 brush walls) are then computed
// at its first draw and drawn again from that copy, byte for byte, until End. check: recompute every
// repeat as well and count the copies that differ (diagnostics, video.gpu_pass_log).
void SceneryPack_BeginReflectionFaces(bool check);
void SceneryPack_EndReflectionFaces();
// Running totals since launch: repeats drawn from the copy, repeats checked, and checked copies that differed.
void SceneryPack_GetReflectionFaceStatus(unsigned long long *reused,unsigned long long *checked,unsigned long long *mismatched);
void SceneryPack_Advance(int step16_16);
// Car state (any rally car, slots 0..7) for reactive spectators (16.16 world position and speed).
void SceneryPack_SetReactionSource(int slot,int x16_16,int z16_16,int speed16_16,bool valid);
void SceneryPack_LogStatus();
// Last actual spectator frame draw, not a promise that a mapping is active.
bool SceneryPack_GetAnimationStatus(unsigned long long *tick,unsigned *frame,unsigned *changes);
// Running totals since launch; callers subtract the previous reading to get a per-frame count. Counts, not timing.
void SceneryPack_GetFrameTotals(unsigned long long *crowdDraws,unsigned long long *crowdTris,unsigned long long *treeTris,unsigned long long *treeUvVertices);
// Diagnostics: running totals (ns, calls) of wall-clock time inside SceneryPack_Draw and inside its whole-tree replacement part.
void SceneryPack_GetTimeSplit(unsigned long long *windMathNs,unsigned long long *submitNs);
void SceneryPack_GetTimeTotals(unsigned long long *replacementNs,unsigned long long *totalNs,unsigned long long *calls);
void SceneryPack_GetTreeStatus(unsigned *replacements,unsigned *wind,unsigned *originalSources,unsigned *farCards);
// 3D tree shells skipped because their bounding sphere was outside the view (video.tree_view_cull), since stage load.
unsigned SceneryPack_GetTreeViewCulled();
// Placed-tree routing since stage load (SceneryAtlas.h): stage meshes matched to a converted tree, and meshes
// whose billboard UV rectangle shows no single converted tree (they keep the original card).
void SceneryPack_GetAtlasStatus(unsigned *routed,unsigned *declined);
// Diagnostics: stage meshes with a fitted tree, distinct fits they share, and fit parts with a vertex buffer.
void SceneryPack_GetFitStatus(unsigned *meshes,unsigned *fits,unsigned *buffers);
#endif
