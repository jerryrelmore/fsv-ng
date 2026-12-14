#ifndef FSV_RENDER_SCENE_H
#define FSV_RENDER_SCENE_H
#include "raylib.h"
#include "core.h"
typedef Color (*SceneColor)(int node);
int renderer_init(void);
void renderer_rebuild(const Block *blocks,int n,SceneColor color,float xmin,float xmax,float zmin,float zmax);
void renderer_prepare(Camera3D camera);
void renderer_draw(Camera3D camera);
int renderer_has_shadow(void);
unsigned renderer_revision(void);
void renderer_shadows(int quality);
void renderer_animation(int enabled);
int renderer_has_shader(void);
void renderer_close(void);
#endif
