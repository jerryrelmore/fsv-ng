#ifndef FSV_NAV_H
#define FSV_NAV_H
typedef struct {float x,y,z;} NavVec;
NavVec nav_forward(float yaw,float pitch);
float nav_wheel_step(float wheel,float reference,int fine);
NavVec nav_dolly(NavVec position,NavVec direction,float distance);
#endif
