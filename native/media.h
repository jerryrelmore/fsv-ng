#ifndef FSV_MEDIA_H
#define FSV_MEDIA_H
#include "raylib.h"
int media_kind(const char *path);
int media_open(unsigned char *data,int len,const char *path,char *error,int error_cap);
void media_tick(void);
void media_close(void);
void media_shutdown(void);
void media_toggle(void);
void media_seek(float fraction);
float media_position(void);
float media_duration(void);
int media_playing(void);
int media_active(void);
int media_frame_ready(void);
Texture2D media_texture(void);
#endif
