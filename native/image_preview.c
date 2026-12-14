#include "image_preview.h"
#include <string.h>
#include <ctype.h>
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_BMP
#define STBI_MAX_DIMENSIONS 8192
#include "stb_image.h"
int image_extension(const char *p){const char *e=strrchr(p,'.');if(!e||strlen(e)>5)return 0;char ext[6];int i=0;for(;e[i];i++)ext[i]=(char)tolower((unsigned char)e[i]);ext[i]=0;return !strcmp(ext,".png")||!strcmp(ext,".jpg")||!strcmp(ext,".jpeg")||!strcmp(ext,".bmp");}
Texture2D decode_preview(const unsigned char *data,int n){Texture2D t={0};int w,h,c;if(!data||n<=0||n>16*1024*1024||!stbi_info_from_memory(data,n,&w,&h,&c)||w<1||h<1||w>8192||h>8192||(long long)w*h>24000000)return t;unsigned char *pixels=stbi_load_from_memory(data,n,&w,&h,&c,4);if(!pixels)return t;Image im={pixels,w,h,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};t=LoadTextureFromImage(im);stbi_image_free(pixels);if(t.id)SetTextureFilter(t,TEXTURE_FILTER_BILINEAR);return t;}
