#ifndef FSV_IMAGE_PREVIEW_H
#define FSV_IMAGE_PREVIEW_H
#include "raylib.h"
int image_extension(const char *path);
Texture2D decode_preview(const unsigned char *data,int n);
#endif
