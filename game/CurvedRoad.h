#ifndef OPENCMR2_CURVED_ROAD_H
#define OPENCMR2_CURVED_ROAD_H
struct GenericFile;
void CurvedRoad_Begin(GenericFile *archive,const char *stage);
void *CurvedRoad_Render();
unsigned CurvedRoad_RenderSize();
void *CurvedRoad_Contact();
#endif
