#include "walk.h"
#include <math.h>
#define EPS .0001f
/* A circular footprint permits corner sliding without square-body snagging. */
static int near(const Block*b,float x,float z){
 float dx=fmaxf(0,fabsf(x-b->x)-b->w*.5f),dz=fmaxf(0,fabsf(z-b->z)-b->d*.5f);
 return dx*dx+dz*dz<(WALK_RADIUS-EPS)*(WALK_RADIUS-EPS);
}
static float top(const Block*b){return b->y+b->h*.5f;}
static float support(const Block*b,int n,float x,float z,float ceiling){
 float y=0;for(int i=0;i<n;i++)if(near(b+i,x,z)&&top(b+i)<=ceiling+EPS)y=fmaxf(y,top(b+i));return y;
}
static int blocked(const Block*b,int n,float x,float z,float feet){
 for(int i=0;i<n;i++)if(near(b+i,x,z)&&top(b+i)>feet+EPS&&b[i].y-b[i].h*.5f<feet+WALK_EYE-EPS)return 1;return 0;
}
int walk_clear(const Block*b,int n,WalkPose p){return !blocked(b,n,p.x,p.z,p.y-WALK_EYE);}
WalkPose walk_land(const Block*b,int n,float x,float z){return (WalkPose){x,support(b,n,x,z,INFINITY)+WALK_EYE,z};}
WalkPose walk_reconcile(const Block*b,int n,WalkPose p){
 float feet=p.y-WALK_EYE;
 /* Preserve the current level if possible, including a roof. Lift only if
    geometry changed and the existing position is now obstructed. */
 float y=support(b,n,p.x,p.z,feet+WALK_STEP);
 if(blocked(b,n,p.x,p.z,y))return walk_land(b,n,p.x,p.z);
 p.y=y+WALK_EYE;return p;
}
WalkPose walk_move(const Block*b,int n,WalkPose p,float dx,float dz){
 if(!isfinite(dx)||!isfinite(dz))return p;
 if(fabsf(dx)+fabsf(dz)<EPS)return p;
 /* Bound the substep to half the body radius. Test the reachable surface
    before testing body clearance; each axis uses the updated support. */
 int steps=(int)ceilf(hypotf(dx,dz)/(WALK_RADIUS*.5f));if(steps<1)steps=1;
 dx/=steps;dz/=steps;
 for(int k=0;k<steps;k++){
  for(int axis=0;axis<2;axis++){
   float x=p.x+(axis==0?dx:0),z=p.z+(axis==1?dz:0);
   if(axis==0?fabsf(dx)<EPS:fabsf(dz)<EPS)continue;
   float feet=support(b,n,x,z,p.y-WALK_EYE+WALK_STEP);
   if(!blocked(b,n,x,z,feet))p=(WalkPose){x,feet+WALK_EYE,z};
  }
 }return p;
}
