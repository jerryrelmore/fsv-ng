#include "layouts.h"
#include "walk.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"Layout line %d: %s\n",__LINE__,#x);return 1;}}while(0)
int main(void){
 Node v[5]={0};for(int i=0;i<5;i++){v[i].first=-1;v[i].next=-1;v[i].parent=-1;v[i].kind=FILE_NODE;}
 v[0].kind=v[1].kind=F_DIR;v[0].first=1;v[1].first=3;v[1].next=2;v[3].next=4;v[1].parent=v[2].parent=0;v[3].parent=v[4].parent=1;
 v[0].size=100;v[1].size=80;v[2].size=20;v[3].size=80;v[4].size=0;
 v[0].path="/fixture";v[1].path="/fixture/sub";v[2].path="/fixture/file";v[3].path="/fixture/sub/file";v[4].path="/fixture/sub/empty";
 Scan s={0};s.nodes=v;s.count=5;Block b[8];CHECK(make_layout(&s,b,8,5,LAYOUT_RADIAL,0)==5);
 Block *a=NULL,*c=NULL,*leaf=NULL;for(int i=0;i<5;i++){if(b[i].node==1)a=b+i;if(b[i].node==2)c=b+i;if(b[i].node==3)leaf=b+i;}
 CHECK(a&&c&&leaf&&a->sweep>c->sweep&&leaf->inner>a->outer&&leaf->sweep<a->sweep+.2f);
 float angle=a->start+a->sweep*.5f,r=(a->inner+a->outer)*.5f,x=r*cosf(angle),z=r*sinf(angle);
 CHECK(radial_near(a,x,z,0));CHECK(!radial_near(a,0,0,0));CHECK(isfinite(radial_ray(a,x,100,z,0,-1,0)));CHECK(!isfinite(radial_ray(a,0,100,0,0,-1,0)));
 /* Every annular plaque reads outer-to-inner and fits its actual roof. */
 for(int i=1;i<5;i++){
  PolarPoint q[4];radial_label_quad(b+i,q);
  float lx=(q[0].x+q[1].x)*.5f,lz=(q[0].z+q[1].z)*.5f;
  float rx=(q[2].x+q[3].x)*.5f,rz=(q[2].z+q[3].z)*.5f;
  CHECK(hypotf(lx,lz)>hypotf(rx,rz));
  float ax=q[3].x-q[0].x,az=q[3].z-q[0].z,dx=q[1].x-q[0].x,dz=q[1].z-q[0].z;
  CHECK(ax*dz-az*dx>0);
  CHECK(fabsf(ax*dx+az*dz)<.001f);
  for(int j=0;j<4;j++)CHECK(radial_near(b+i,q[j].x,q[j].z,0));
 }
 WalkPose p=walk_land(b,5,x,z);CHECK(fabsf(p.y-a->h-WALK_EYE)<.001f);
 CHECK(make_layout(&s,b,8,1,LAYOUT_TOPOLOGY,0)==5);CHECK(b[0].node==0&&b[0].x==0&&b[0].z==0);CHECK(fabsf(hypotf(b[1].x,b[1].z)-hypotf(b[2].x,b[2].z))<.001f);CHECK(hypotf(b[3].x,b[3].z)>hypotf(b[1].x,b[1].z));CHECK(hypotf(b[1].x-b[2].x,b[1].z-b[2].z)>5.5f);
 CHECK(make_layout(&s,b,3,1,LAYOUT_TOPOLOGY,0)==3);CHECK(b[0].node==0);
 char path[PATH_CAP];CHECK(explorer_path(&s,1,path,sizeof path)&&!strcmp(path,"/fixture/sub"));CHECK(explorer_path(&s,3,path,sizeof path)&&!strcmp(path,"/fixture/sub"));
 v[2].path="sftp://user@host/file";CHECK(!explorer_path(&s,2,path,sizeof path));CHECK(!explorer_path(&s,-1,path,sizeof path));
 /* Six balanced branches and twelve leaves must occupy all azimuths. */
 Node snow[19]={0};Block network[19];Scan net={0};net.nodes=snow;net.count=19;
 for(int i=0;i<19;i++){snow[i].first=snow[i].next=snow[i].parent=-1;snow[i].kind=FILE_NODE;}
 snow[0].first=1;snow[0].kind=F_DIR;
 for(int i=1;i<=6;i++){snow[i].kind=F_DIR;snow[i].parent=0;snow[i].next=i<6?i+1:-1;int j=7+(i-1)*2;snow[i].first=j;snow[j].next=j+1;snow[j].parent=snow[j+1].parent=i;}
 CHECK(topology_layout(&net,network,19,0)==19);
 int quadrants=0;for(int i=1;i<=6;i++){quadrants|=1<<((network[i].x>0?1:0)+(network[i].z>0?2:0));CHECK(fabsf(hypotf(network[i].x,network[i].z)-12)<.001f);}
 CHECK(quadrants==15);
 for(int i=1;i<19;i++)for(int j=i+1;j<19;j++)CHECK(hypotf(network[i].x-network[j].x,network[i].z-network[j].z)>5.5f);
 puts("Radial signage, network topology and explorer path tests passed.");return 0;
}
