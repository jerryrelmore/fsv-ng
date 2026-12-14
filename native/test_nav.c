#include "nav.h"
#include <math.h>
#include <stdio.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"Navigation line %d: %s\n",__LINE__,#x);return 1;}}while(0)
#define EQ(a,b) (fabsf((a)-(b))<.0001f)
int main(void){
 NavVec d=nav_forward(0,0),p={1,2,3};CHECK(EQ(d.x,0)&&EQ(d.y,0)&&EQ(d.z,1));
 float step=nav_wheel_step(1,10,0);CHECK(step>0&&EQ(nav_wheel_step(-1,10,0),-step));
 NavVec a=nav_dolly(p,d,step);CHECK(EQ(a.x,1)&&EQ(a.y,2)&&EQ(a.z,3+step));
 d=nav_forward(1.1f,.6f);a=nav_dolly(p,d,40);CHECK(a.y>p.y&&a.x>p.x&&a.z>p.z);
 NavVec b=nav_dolly(a,d,-40);CHECK(EQ(b.x,p.x)&&EQ(b.y,p.y)&&EQ(b.z,p.z));
 CHECK(nav_wheel_step(1,0,0)>0);CHECK(nav_wheel_step(1,10,1)<step);
 CHECK(EQ(nav_speed_multiplier(NAV_SPEED_DEFAULT),2.f));CHECK(EQ(nav_speed_multiplier(0),.5f));CHECK(EQ(nav_speed_multiplier(NAV_SPEED_COUNT-1),8.f));CHECK(nav_speed_step(0,-1)==0);CHECK(nav_speed_step(NAV_SPEED_COUNT-1,1)==NAV_SPEED_COUNT-1);CHECK(nav_speed_step(NAV_SPEED_DEFAULT,1)==4);CHECK(nav_speed_step(NAV_SPEED_DEFAULT,-1)==2);
 NavFocus focus=nav_focus((NavVec){3,4,12},(NavVec){3,0,0},1,0);
 CHECK(focus.distance<sqrtf(160.f)&&focus.pitch>0&&EQ(focus.yaw,0));
 NavFocus away=nav_focus((NavVec){3,4,12},(NavVec){3,0,0},-1,0);CHECK(away.distance>sqrtf(160.f));
 CHECK(nav_focus((NavVec){3,4,12},(NavVec){3,0,0},1,1).distance>focus.distance);
 puts("Camera dolly, focus and movement speed tests passed.");return 0;
}
