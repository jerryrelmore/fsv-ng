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
