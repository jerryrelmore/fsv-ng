#ifndef FSV_NAV_H
#define FSV_NAV_H
#define NAV_SPEED_COUNT 7
#define NAV_SPEED_DEFAULT 3
float nav_speed_multiplier(int level);
int nav_speed_step(int level,int direction);
typedef struct {float x,y,z;} NavVec;
NavVec nav_forward(float yaw,float pitch);
float nav_wheel_step(float wheel,float reference,int fine);
/* Project the cursor hit onto the existing viewing axis, then scale depth.
 * This helper cannot change the camera orientation. */
float nav_center_zoom(float distance,float wheel,int fine);
float nav_pan_zoom_depth(NavVec eye,NavVec hit,NavVec forward,float wheel,int fine);
NavVec nav_dolly(NavVec position,NavVec direction,float distance);
#endif
