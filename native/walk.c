#include "walk.h"
#include "layouts.h"
#include <math.h>
#define EPS .0001f
/* A circular footprint permits corner sliding without square-body snagging. */
static int near(const Block*b,float x,float z){
 if(b->segments)return radial_near(b,x,z,WALK_RADIUS-EPS);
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
/* Broad phase: only geometry intersecting the swept horizontal footprint
 * can affect this move. Keep the original array if the local buffer fills. */
static int candidates(const Block*b,int n,WalkPose p,float dx,float dz,Block*out,int cap,int air){
 float x0=fminf(p.x,p.x+dx)-WALK_RADIUS,x1=fmaxf(p.x,p.x+dx)+WALK_RADIUS;
 float z0=fminf(p.z,p.z+dz)-WALK_RADIUS,z1=fmaxf(p.z,p.z+dz)+WALK_RADIUS;int k=0;
 for(int i=0;i<n;i++){const Block*v=b+i;
 if(v->x+v->w*.5f<x0||v->x-v->w*.5f>x1||v->z+v->d*.5f<z0||v->z-v->d*.5f>z1)continue;
 if(air&&(top(v)<=p.y-WALK_EYE+EPS||v->y-v->h*.5f>=p.y-EPS))continue;
 if(k==cap)return -1;out[k++]=*v;
 }return k;
}
WalkPose walk_move(const Block*b,int n,WalkPose p,float dx,float dz){
 if(!isfinite(dx)||!isfinite(dz))return p;
 if(fabsf(dx)+fabsf(dz)<EPS)return p;
 Block local[128];int k=candidates(b,n,p,dx,dz,local,128,0);if(k>=0){b=local;n=k;}if(!n)return (WalkPose){p.x+dx,WALK_EYE,p.z+dz};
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

/* Elevated walking preserves the chosen absolute height. Horizontal motion
 * still collides with taller structures; descending stops on the first roof. */
WalkPose walk_air_move(const Block*b,int n,WalkPose p,float dx,float dz){
 if(!isfinite(dx)||!isfinite(dz))return p;
 if(fabsf(dx)+fabsf(dz)<EPS)return p;
 Block local[128];int k=candidates(b,n,p,dx,dz,local,128,1);if(k>=0){b=local;n=k;}if(!n)return (WalkPose){p.x+dx,p.y,p.z+dz};
 int steps=(int)ceilf(hypotf(dx,dz)/(WALK_RADIUS*.5f));if(steps<1)steps=1;
 dx/=steps;dz/=steps;float feet=p.y-WALK_EYE;
 for(int i=0;i<steps;i++){
  if(!blocked(b,n,p.x+dx,p.z,feet))p.x+=dx;
  if(!blocked(b,n,p.x,p.z+dz,feet))p.z+=dz;
 }return p;
}
WalkPose walk_altitude(const Block*b,int n,WalkPose p,float dy){
 if(!isfinite(dy)||fabsf(dy)<EPS)return p;
 float feet=p.y-WALK_EYE;
 if(dy<0){float floor=support(b,n,p.x,p.z,feet);p.y=fmaxf(floor+WALK_EYE,p.y+dy);}
 else{
  // Climb vertically past open sky, but do not cross a solid overhang.
  float end=p.y+dy;for(int i=0;i<n;i++)if(near(b+i,p.x,p.z)){
   float bottom=b[i].y-b[i].h*.5f;if(bottom>=p.y-EPS&&bottom<end)end=bottom;
  }p.y=fmaxf(p.y,end);
 }return p;
}
WalkPose walk_air_reconcile(const Block*b,int n,WalkPose p){
 if(p.y<WALK_EYE)p.y=WALK_EYE;
 if(!walk_clear(b,n,p))return walk_land(b,n,p.x,p.z);
 return p;
}
