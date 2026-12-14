#include "walk.h"
#include <stdio.h>
#include <math.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"Walk line %d: %s\n",__LINE__,#x);return 1;}}while(0)
#define EQ(a,b) (fabsf((a)-(b))<.001f)
static Block box(float x,float z,float w,float d,float bottom,float h,int node){return (Block){x,bottom+h/2,z,w,h,d,node};}
int main(void){
 /* A .70 directory platform was impossible to mount with the old .55 step. */
 Block platform=box(0,0,4,4,0,.70f,0);
 WalkPose p=walk_land(&platform,1,-3,0);
 p=walk_move(&platform,1,p,2,0);CHECK(EQ(p.x,-1)&&EQ(p.y,.70f+WALK_EYE)&&walk_clear(&platform,1,p));
 p=walk_move(&platform,1,p,4,0);CHECK(EQ(p.x,3)&&EQ(p.y,WALK_EYE));
 /* Adjacent raised directory on a platform, and a tall file wall. */
 Block b[]={box(0,0,10,10,0,.65f,0),box(0,0,3,3,.65f,.7f,1),box(0,0,1,1,1.35f,7,2)};
 p=walk_land(b,3,-3,0);p=walk_move(b,3,p,2,0);CHECK(EQ(p.x,-1)&&EQ(p.y,1.35f+WALK_EYE));
 p=walk_move(b,3,p,3,0);CHECK(p.x<-.5f&&p.x>-.65f&&walk_clear(b,3,p));
 p=walk_move(b,3,p,0,1.2f);CHECK(EQ(p.z,1.2f)&&walk_clear(b,3,p));
 /* Land on a file roof, move on it, then descend without getting stuck. */
 p=walk_land(b,3,0,0);CHECK(EQ(p.y,8.35f+WALK_EYE));p=walk_move(b,3,p,.2f,0);CHECK(EQ(p.y,8.35f+WALK_EYE));p=walk_move(b,3,p,2,0);CHECK(EQ(p.y,.65f+WALK_EYE)&&walk_clear(b,3,p));
 /* .30 wide alley, circular body .16 diameter, no tunneling at boosted speed. */
 Block alley[]={box(-1.15f,0,2,8,0,8,0),box(1.15f,0,2,8,0,8,1)};
 p=walk_land(alley,2,0,-5);p=walk_move(alley,2,p,0,10);CHECK(EQ(p.z,5)&&EQ(p.x,0)&&EQ(p.y,WALK_EYE));
 p=walk_land(alley,2,-3,0);p=walk_move(alley,2,p,6,0);CHECK(p.x<-2.15f&&walk_clear(alley,2,p));
 /* A live refresh must not strand the player inside a growing block. */
 p=walk_land(NULL,0,0,0);p=walk_reconcile(alley,2,p);CHECK(EQ(p.y,WALK_EYE));p=walk_reconcile(b,3,p);CHECK(walk_clear(b,3,p));CHECK(EQ(p.y,8.35f+WALK_EYE));
 /* Check a real MapV layout, not only synthetic isolated boxes. */
 Node nodes[3]={0};nodes[0].kind=F_DIR;nodes[0].first=1;nodes[0].size=2000000000;
 for(int i=1;i<3;i++){nodes[i].kind=FILE_NODE;nodes[i].size=1000000000;nodes[i].first=-1;nodes[i].next=i==1?2:-1;}
 Scan s={0};s.nodes=nodes;s.count=3;Block city[3];CHECK(make_layout(&s,city,3,2,0,0)==3);
 float gap=fabsf(city[1].x-city[2].x)-(city[1].w+city[2].w)/2;
 CHECK(gap>=2*WALK_RADIUS);float x=(city[1].x+city[1].w/2+city[2].x-city[2].w/2)*.5f;
 p=walk_land(city,3,x,-city[0].d/2-1);p=walk_move(city,3,p,0,city[0].d+2);CHECK(EQ(p.z,city[0].d/2+1)&&EQ(p.y,WALK_EYE));
 /* Altitude has no building-dependent ceiling. Travel above roofs at a
    fixed height, descend onto a rooftop, then resume ground movement. */
 p=walk_land(b,3,-3,0);p=walk_altitude(b,3,p,1000);
 CHECK(p.y>1000&&walk_clear(b,3,p));float high=p.y;
 p=walk_air_move(b,3,p,3,0);CHECK(EQ(p.x,0)&&EQ(p.y,high));
 p=walk_altitude(b,3,p,-2000);CHECK(EQ(p.y,8.35f+WALK_EYE)&&walk_clear(b,3,p));
 p=walk_altitude(b,3,p,50);p=walk_air_reconcile(b,3,p);CHECK(p.y>50);
 p=walk_air_move(b,3,p,5,0);CHECK(p.x>4.99f&&p.y>50);
 p=walk_altitude(b,3,p,-100);CHECK(EQ(p.y,.65f+WALK_EYE));
 puts("Walk navigation regression checks passed.");return 0;
}
