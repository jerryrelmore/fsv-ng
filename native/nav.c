#include "nav.h"
#include <math.h>
NavVec nav_forward(float yaw,float pitch){
 return (NavVec){sinf(yaw)*cosf(pitch),sinf(pitch),cosf(yaw)*cosf(pitch)};
}
float nav_wheel_step(float wheel,float reference,int fine){
 if(!isfinite(wheel)||!isfinite(reference))return 0;
 // No distance-to-target clamp: a scroll can pass straight through the focus point.
 float step=fmaxf(.18f,reference*.12f);
 return wheel*step*(fine?.20f:1.f);
}
NavVec nav_dolly(NavVec p,NavVec d,float amount){
 return (NavVec){p.x+d.x*amount,p.y+d.y*amount,p.z+d.z*amount};
}

float nav_speed_multiplier(int level){static const float levels[NAV_SPEED_COUNT]={.5f,1.f,1.5f,2.f,3.f,4.f,8.f};if(level<0)level=0;if(level>=NAV_SPEED_COUNT)level=NAV_SPEED_COUNT-1;return levels[level];}
int nav_speed_step(int level,int direction){if(level<0)level=0;if(level>=NAV_SPEED_COUNT)level=NAV_SPEED_COUNT-1;if(direction>0&&level<NAV_SPEED_COUNT-1)level++;else if(direction<0&&level>0)level--;return level;}

NavFocus nav_focus(NavVec eye,NavVec target,float wheel,int fine){
 float x=eye.x-target.x,y=eye.y-target.y,z=eye.z-target.z;
 float d=sqrtf(x*x+y*y+z*z);if(d<.05f)d=.05f;
 float pitch=asinf(fmaxf(-1,fminf(1,y/d)));
 float yaw=atan2f(x,z);
 float zoom=d*expf(-fmaxf(-12,fminf(12,wheel))*(fine?.035f:.19f));
 return (NavFocus){yaw,pitch,fmaxf(.08f,zoom)};
}
