#ifndef FSV_WALK_H
#define FSV_WALK_H
#include "core.h"
#define WALK_EYE .72f
#define WALK_RADIUS .08f
#define WALK_STEP .75f
#define WALK_GUTTER .30f
typedef struct {float x,y,z;} WalkPose;
/* y is eye height; all cuboids are the actual rendered geometry. */
WalkPose walk_land(const Block *blocks,int count,float x,float z);
WalkPose walk_reconcile(const Block *blocks,int count,WalkPose p);
WalkPose walk_move(const Block *blocks,int count,WalkPose p,float dx,float dz);
WalkPose walk_air_move(const Block *blocks,int count,WalkPose p,float dx,float dz);
WalkPose walk_altitude(const Block *blocks,int count,WalkPose p,float dy);
WalkPose walk_air_reconcile(const Block *blocks,int count,WalkPose p);
int walk_clear(const Block *blocks,int count,WalkPose p);
#endif
