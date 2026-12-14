#include "layouts.h"
#include <math.h>
#include <stdlib.h>
#define TAU 6.2831853071795864769
#define EPS .000001f
void radial_quad(const Block*b,int seg,PolarPoint q[4]){
 double a=b->start+(double)b->sweep*seg/b->segments,c=b->start+(double)b->sweep*(seg+1)/b->segments;
 q[0]=(PolarPoint){b->inner*(float)cos(a),b->inner*(float)sin(a)};
 q[1]=(PolarPoint){b->outer*(float)cos(a),b->outer*(float)sin(a)};
 q[2]=(PolarPoint){b->outer*(float)cos(c),b->outer*(float)sin(c)};
 q[3]=(PolarPoint){b->inner*(float)cos(c),b->inner*(float)sin(c)};
}
static void sector(Block*b,int node,float r0,float r1,double a,double span,float h){
 *b=(Block){0};b->node=node;b->y=h*.5f;b->h=h;b->inner=r0;b->outer=r1;b->start=(float)a;b->sweep=(float)span;
 b->segments=(int)ceil(span/(TAU/32));if(b->segments<1)b->segments=1;if(b->segments>32)b->segments=32;
 float xmin=1e30f,xmax=-1e30f,zmin=1e30f,zmax=-1e30f;
 for(int i=0;i<b->segments;i++){PolarPoint q[4];radial_quad(b,i,q);for(int k=0;k<4;k++){xmin=fminf(xmin,q[k].x);xmax=fmaxf(xmax,q[k].x);zmin=fminf(zmin,q[k].z);zmax=fmaxf(zmax,q[k].z);}}
 b->x=(xmin+xmax)*.5f;b->z=(zmin+zmax)*.5f;b->w=fmaxf(.0001f,xmax-xmin);b->d=fmaxf(.0001f,zmax-zmin);
}
/* Contiguous angular allocations, with a small equal-share floor for tiny
 * and zero-byte files. Geometry follows observed logical size, not blocks on disk. */
static void children(Scan*s,Block*b,int*n,int max,int parent,int level,int depth,int uniform,double a,double span,float hub,float band){
 if(level>depth||*n>=max)return;
 int count=0;double total=0;
 for(int j=s->nodes[parent].first;j>=0;j=s->nodes[j].next){count++;total+=(double)s->nodes[j].size;}
 if(!count)return;double at=a;float r0=hub+(level-1)*band+.18f,r1=hub+level*band-.18f;
 for(int j=s->nodes[parent].first;j>=0&&*n<max;j=s->nodes[j].next){
  Node*v=&s->nodes[j];double fraction=total>0?.08/count+.92*(double)v->size/total:1.0/count;
  double angle=span*fraction;if(v->next<0)angle=a+span-at;
  if(angle<1e-7){at+=angle;continue;}
  double gap=fmin(angle*.20,.30/fmax(r0,1.f));
  sector(b+(*n)++,j,r0,r1,at+gap*.5,angle-gap,height(v->size,v->kind,uniform));
  if(v->kind==F_DIR)children(s,b,n,max,j,level+1,depth,uniform,at,angle,hub,band);
  at+=angle;
 }
}
int radial_layout(Scan*s,Block*b,int max,int depth,int uniform){
 if(!s||!s->count||max<1)return 0;
 if(depth<1)depth=1;if(depth>5)depth=5;
 int root_children=0;for(int j=s->nodes[0].first;j>=0;j=s->nodes[j].next)root_children++;
 float hub=fminf(25,fmaxf(5,sqrtf((float)root_children)*1.8f)),band=fminf(20,fmaxf(7,sqrtf((float)root_children)*1.15f));
 sector(b,0,0,hub-.18f,0,TAU,height(s->nodes[0].size,F_DIR,uniform));int n=1;
 children(s,b,&n,max,0,1,depth,uniform,0,TAU,hub,band);return n;
}
static float cross(PolarPoint a,PolarPoint b,float x,float z){return (b.x-a.x)*(z-a.z)-(b.z-a.z)*(x-a.x);}
static float edge_distance(PolarPoint a,PolarPoint b,float x,float z){
 float dx=b.x-a.x,dz=b.z-a.z,l=dx*dx+dz*dz;
 float t=l>EPS?fmaxf(0,fminf(1,((x-a.x)*dx+(z-a.z)*dz)/l)):0;
 dx=x-a.x-t*dx;dz=z-a.z-t*dz;return dx*dx+dz*dz;
}
int radial_near(const Block*b,float x,float z,float radius){
 if(x<b->x-b->w*.5f-radius||x>b->x+b->w*.5f+radius||z<b->z-b->d*.5f-radius||z>b->z+b->d*.5f+radius)return 0;
 for(int i=0;i<b->segments;i++){PolarPoint q[4];radial_quad(b,i,q);int inside=1;for(int j=0;j<4;j++){PolarPoint a=q[j],c=q[(j+1)%4];if(cross(a,c,x,z)<-EPS)inside=0;if(radius>0&&edge_distance(a,c,x,z)<radius*radius)return 1;}if(inside)return 1;}
 return 0;
}
static int clip(float value,float slope,float*lo,float*hi){
 if(fabsf(slope)<EPS)return value>=-EPS;
 float t=-value/slope;if(slope>0)*lo=fmaxf(*lo,t);else *hi=fminf(*hi,t);
 return *lo<=*hi;
}
float radial_ray(const Block*b,float x,float y,float z,float dx,float dy,float dz){
 float best=INFINITY,low=b->y-b->h*.5f,high=b->y+b->h*.5f;
 for(int i=0;i<b->segments;i++){PolarPoint q[4];radial_quad(b,i,q);float lo=-INFINITY,hi=INFINITY;
  if(!clip(y-low,dy,&lo,&hi)||!clip(high-y,-dy,&lo,&hi))continue;int ok=1;
  for(int j=0;j<4;j++){PolarPoint a=q[j],c=q[(j+1)%4];if(!clip(cross(a,c,x,z),(c.x-a.x)*dz-(c.z-a.z)*dx,&lo,&hi)){ok=0;break;}}
  if(ok&&hi>=0){float t=lo>=0?lo:hi;if(t<best)best=t;}
 }return best;
}
/* Breadth-first prefix: every visible node has its visible parent.
 * Allocate non-overlapping subtree widths bottom-up; lay out top-down.
 * Depth is the actual scanned hierarchy, not the MapV depth selector. */
typedef struct {int node,parent,level;float width,next,left;} Entry;
int topology_layout(Scan*s,Block*b,int max,int uniform){
 if(!s||!s->count||max<1)return 0;
 Entry *e=calloc((size_t)max,sizeof *e);if(!e)return 0;
 int n=1;e[0].node=0;e[0].parent=-1;
 for(int i=0;i<n&&n<max;i++)for(int j=s->nodes[e[i].node].first;j>=0&&n<max;j=s->nodes[j].next){e[n].node=j;e[n].parent=i;e[n].level=e[i].level+1;n++;}
 for(int i=n-1;i>=0;i--){e[i].width=fmaxf(4.8f,e[i].width);if(e[i].parent>=0)e[e[i].parent].width+=e[i].width;}
 e[0].left=-e[0].width*.5f;
 for(int i=0;i<n;i++){
  if(e[i].parent>=0){Entry*p=&e[e[i].parent];e[i].left=p->left+p->next;p->next+=e[i].width;}
  Node*v=&s->nodes[e[i].node];float w=v->kind==F_DIR?3.6f:2.7f,h=height(v->size,v->kind,uniform);
  b[i]=(Block){e[i].left+e[i].width*.5f,h*.5f,e[i].level*12.f,w,h,3.6f,e[i].node};
 }
 free(e);return n;
}
