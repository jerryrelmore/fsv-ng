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
 // Same viewing direction for every cursor position at the same axial depth.
 NavVec eye={3,4,12},forward={0,0,-1},hit={9,8,0};
 float in=nav_pan_zoom_depth(eye,hit,forward,1,0);
 float out=nav_pan_zoom_depth(eye,hit,forward,-1,0);
 CHECK(in<12&&out>12);
 CHECK(EQ(in,nav_pan_zoom_depth(eye,(NavVec){-8,-2,0},forward,1,0)));
 CHECK(nav_pan_zoom_depth(eye,hit,forward,1,1)>in);
 NavVec new_eye=nav_dolly(hit,forward,-in);
 CHECK(EQ(new_eye.x,hit.x)&&EQ(new_eye.y,hit.y)&&EQ(hit.z-new_eye.z,-in));
 float again=nav_pan_zoom_depth(new_eye,hit,forward,1,0);
 CHECK(again<in);
 // Angled camera: translation retains the original forward vector.
 forward=nav_forward(.8f,-.45f);hit=nav_dolly(eye,forward,30);
 in=nav_pan_zoom_depth(eye,hit,forward,1,0);
 new_eye=nav_dolly(hit,forward,-in);
 CHECK(EQ((hit.x-new_eye.x)/in,forward.x)&&EQ((hit.y-new_eye.y)/in,forward.y)&&EQ((hit.z-new_eye.z)/in,forward.z));
 CHECK(nav_pan_zoom_depth(eye,eye,forward,12,0)>=.08f);
 // Shift zoom changes distance only, with identical scaling to cursor zoom.
 float centered=nav_center_zoom(12,1,0);
 CHECK(centered<12&&nav_center_zoom(12,-1,0)>12);
 CHECK(EQ(centered,nav_pan_zoom_depth((NavVec){3,4,12},(NavVec){3,4,0},(NavVec){0,0,-1},1,0)));
 CHECK(EQ(nav_center_zoom(centered,-1,0),12));
 CHECK(EQ(nav_center_zoom(centered,1,0),nav_center_zoom(12,2,0)));
 CHECK(nav_center_zoom(12,1,1)>centered);
 CHECK(nav_center_zoom(.08f,1,0)>=.08f);
 puts("Camera dolly, centered zoom, fixed-angle pan/zoom and movement speed tests passed.");return 0;
}
