#ifndef _RALLY_ROUTE_H
#define _RALLY_ROUTE_H

#include "FixedPoint.h"
#include "RallyRouteNode.h"

// Route nodes of the current stage (0x2c bytes each) and the three-entry cache
// of node directions built by RallyRoute_GetNodeDirection.

// GLOBAL: CMR2 0x00538a8c
extern short g_routeDirKey[3];
// GLOBAL: CMR2 0x00538a9c
extern RallyRouteNode *g_routeNodes;
extern int g_unk0x00538a88;    // nodes in g_routeNodes; g_routeNodeCount ends at the checkpoint
// GLOBAL: CMR2 0x00538aa0
extern short g_routeDirCount;
// GLOBAL: CMR2 0x00538b68
extern FixVector g_routeDir[3];

extern int g_routeNodeCount;

void RallyRoute_GetNodeDirection(FixVector *pOut, unsigned int nodeIndex);

#endif
