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

/* Conventional zoom has no cursor or target input. */
float nav_center_zoom(float distance,float wheel,int fine){
 if(!isfinite(distance))return .08f;
 if(!isfinite(wheel))return fmaxf(.08f,distance);
 return fmaxf(.08f,fmaxf(.08f,distance)*expf(-fmaxf(-12.f,fminf(12.f,wheel))*(fine?.035f:.19f)));
}
float nav_pan_zoom_depth(NavVec eye,NavVec hit,NavVec forward,float wheel,int fine){
 float x=hit.x-eye.x,y=hit.y-eye.y,z=hit.z-eye.z;
 float depth=x*forward.x+y*forward.y+z*forward.z;
 if(!isfinite(depth)||!isfinite(wheel))return .08f;
 depth=fmaxf(.08f,depth);
 return nav_center_zoom(depth,wheel,fine);
}
