#ifndef FSV_LAYOUTS_H
#define FSV_LAYOUTS_H
#include "core.h"
typedef struct {float x,z;} PolarPoint;
void radial_quad(const Block *b,int segment,PolarPoint out[4]);
/* Top-left, bottom-left, bottom-right, top-right in text coordinates. */
void radial_label_quad(const Block *b,PolarPoint out[4]);
int radial_layout(Scan *s,Block *b,int max,int depth,int uniform);
int topology_layout(Scan *s,Block *b,int max,int uniform);
int radial_near(const Block *b,float x,float z,float radius);
float radial_ray(const Block *b,float x,float y,float z,float dx,float dy,float dz);
#endif
