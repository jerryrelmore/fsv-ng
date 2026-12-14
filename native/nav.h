#ifndef FSV_NAV_H
#define FSV_NAV_H
#define NAV_SPEED_COUNT 7
#define NAV_SPEED_DEFAULT 3
float nav_speed_multiplier(int level);
int nav_speed_step(int level,int direction);
typedef struct {float x,y,z;} NavVec;
NavVec nav_forward(float yaw,float pitch);
float nav_wheel_step(float wheel,float reference,int fine);
typedef struct {float yaw,pitch,distance;} NavFocus;
NavFocus nav_focus(NavVec eye,NavVec target,float wheel,int fine);
NavVec nav_dolly(NavVec position,NavVec direction,float distance);
#endif
