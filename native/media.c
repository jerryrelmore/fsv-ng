/* Native audio through raylib; optional VLC 3.x video via its public C ABI.
 * Video is read from an in-memory bounded file, never a network URL. */
#include "media.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdint.h>
#include <stddef.h>
#include <wchar.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOGDI
#define NOUSER
#include <windows.h>
typedef HMODULE Library;
static Library lib_open(void){wchar_t p[4096];DWORD n=GetEnvironmentVariableW(L"ProgramFiles",p,4096);if(!n||n>4000)return NULL;wcscat(p,L"\\VideoLAN\\VLC\\libvlc.dll");return LoadLibraryExW(p,NULL,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);}
#define SYM(l,n) GetProcAddress(l,n)
#define LIB_CLOSE FreeLibrary
static CRITICAL_SECTION mutex;
#define LOCK() EnterCriticalSection(&mutex)
#define UNLOCK() LeaveCriticalSection(&mutex)
#define MUTEX_INIT() InitializeCriticalSection(&mutex)
#define MUTEX_CLOSE() DeleteCriticalSection(&mutex)
#else
#include <dlfcn.h>
#include <pthread.h>
typedef void* Library;
static Library lib_open(void){return dlopen("libvlc.so.5",RTLD_NOW|RTLD_LOCAL);}
#define SYM(l,n) dlsym(l,n)
#define LIB_CLOSE dlclose
static pthread_mutex_t mutex;
#define LOCK() pthread_mutex_lock(&mutex)
#define UNLOCK() pthread_mutex_unlock(&mutex)
#define MUTEX_INIT() pthread_mutex_init(&mutex,NULL)
#define MUTEX_CLOSE() pthread_mutex_destroy(&mutex)
#endif
typedef int (*OpenCB)(void*,void**,uint64_t*);
typedef ptrdiff_t (*ReadCB)(void*,unsigned char*,size_t);
typedef int (*SeekCB)(void*,uint64_t);
typedef void (*CloseCB)(void*);
typedef void* (*LockCB)(void*,void**);
typedef void (*UnlockCB)(void*,void*,void *const*);
typedef void (*DisplayCB)(void*,void*);
typedef struct {
 const char *(*get_version)(void);
 void *(*new_instance)(int,const char *const*);
 void (*release)(void*);
 void *(*media_new_callbacks)(void*,OpenCB,ReadCB,SeekCB,CloseCB,void*);
 void (*media_release)(void*);
 void *(*player_new)(void*);
 void (*player_release)(void*);
 void (*video_callbacks)(void*,LockCB,UnlockCB,DisplayCB,void*);
 void (*video_format)(void*,const char*,unsigned,unsigned,unsigned);
 int (*play)(void*);
 void (*stop)(void*);
 void (*pause)(void*,int);
 int (*is_playing)(void*);
 int64_t (*get_length)(void*);
 int64_t (*get_time)(void*);
 void (*set_time)(void*,int64_t);
} API;
static API a;static Library lib;static void *instance,*player;static Music music;static int active,audio_init,locked,dirty,paused,frame_ready;
static unsigned char *owned,*pixels;static size_t bytes;static Texture2D texture;
#define VW 960
#define VH 540
static const char *ext(const char*p){static char s[12];const char *e=strrchr(p,'.');if(!e||strlen(e)>=sizeof s)return "";size_t i=0;for(;e[i];i++)s[i]=(char)tolower((unsigned char)e[i]);s[i]=0;return s;}
int media_kind(const char*p){const char*e=ext(p);if(!strcmp(e,".wav")||!strcmp(e,".mp3")||!strcmp(e,".ogg")||!strcmp(e,".flac"))return 1;if(!strcmp(e,".mp4")||!strcmp(e,".mkv")||!strcmp(e,".webm")||!strcmp(e,".avi")||!strcmp(e,".mov")||!strcmp(e,".mpeg")||!strcmp(e,".mpg")||!strcmp(e,".m4a")||!strcmp(e,".aac"))return 2;return 0;}
static int open_cb(void*o,void**out,uint64_t*size){(void)o;size_t *pos=calloc(1,sizeof *pos);if(!pos)return -1;*out=pos;*size=bytes;return 0;}
static ptrdiff_t read_cb(void*o,unsigned char*b,size_t n){size_t *pos=o;if(n>bytes-*pos)n=bytes-*pos;memcpy(b,owned+*pos,n);*pos+=n;return (ptrdiff_t)n;}
static int seek_cb(void*o,uint64_t pos){if(pos>bytes)return -1;*(size_t*)o=(size_t)pos;return 0;}
static void close_cb(void*o){free(o);}
static void *lock_cb(void*o,void**planes){(void)o;LOCK();*planes=pixels;return NULL;}
static void unlock_cb(void*o,void*pic,void *const*planes){(void)o;(void)pic;(void)planes;dirty=1;UNLOCK();}
static void display_cb(void*o,void*p){(void)o;(void)p;}
static int load_vlc(void){
if(lib)return 1;lib=lib_open();if(!lib)return 0;
#define LOAD(field,name) do {a.field=(void*)SYM(lib,name);if(!a.field)goto fail;}while(0)
LOAD(get_version,"libvlc_get_version");if(strncmp(a.get_version(),"3.",2))goto fail;
LOAD(new_instance,"libvlc_new");LOAD(release,"libvlc_release");LOAD(media_new_callbacks,"libvlc_media_new_callbacks");LOAD(media_release,"libvlc_media_release");LOAD(player_new,"libvlc_media_player_new_from_media");LOAD(player_release,"libvlc_media_player_release");
LOAD(video_callbacks,"libvlc_video_set_callbacks");LOAD(video_format,"libvlc_video_set_format");LOAD(play,"libvlc_media_player_play");LOAD(stop,"libvlc_media_player_stop");LOAD(pause,"libvlc_media_player_set_pause");LOAD(is_playing,"libvlc_media_player_is_playing");LOAD(get_length,"libvlc_media_player_get_length");LOAD(get_time,"libvlc_media_player_get_time");LOAD(set_time,"libvlc_media_player_set_time");
#undef LOAD
return 1;
fail:LIB_CLOSE(lib);lib=NULL;memset(&a,0,sizeof a);return 0;}
void media_close(void){if(active==1){StopMusicStream(music);UnloadMusicStream(music);}if(player){a.stop(player);a.player_release(player);player=NULL;}if(instance){a.release(instance);instance=NULL;}if(texture.id)UnloadTexture(texture);texture=(Texture2D){0};if(locked){MUTEX_CLOSE();locked=0;}free(pixels);pixels=NULL;free(owned);owned=NULL;bytes=0;active=dirty=paused=frame_ready=0;}
void media_shutdown(void){media_close();if(audio_init){CloseAudioDevice();audio_init=0;}if(lib){LIB_CLOSE(lib);lib=NULL;}}
int media_open(unsigned char*data,int len,const char*path,char*err,int en){
media_close();owned=data;bytes=len>0?(size_t)len:0;if(!bytes){snprintf(err,en,"Empty media file");goto fail;}
if(media_kind(path)==1){if(!audio_init){InitAudioDevice();audio_init=IsAudioDeviceReady();}if(!audio_init){snprintf(err,en,"No audio playback device");goto fail;}
music=LoadMusicStreamFromMemory(ext(path),owned,len);if(!IsMusicValid(music)){snprintf(err,en,"Audio format could not be decoded");goto fail;}music.looping=false;active=1;PlayMusicStream(music);return 1;}
if(!load_vlc()){snprintf(err,en,"Video preview requires VLC 3.x installed (64-bit on Windows; libvlc5 on Linux).");goto fail;}
const char*args[]={"--no-video-title-show","--no-osd","--no-sub-autodetect-file","--no-audio"};instance=a.new_instance(getenv("FSV_VIDEO_SMOKE")?4:3,args);if(!instance){snprintf(err,en,"Could not initialize VLC");goto fail;}
void*m=a.media_new_callbacks(instance,open_cb,read_cb,seek_cb,close_cb,&bytes);if(!m){snprintf(err,en,"Cannot open media stream");goto fail;}
player=a.player_new(m);a.media_release(m);if(!player){snprintf(err,en,"Cannot create video player");goto fail;}
pixels=calloc((size_t)VW*VH,4);if(!pixels){snprintf(err,en,"Out of memory");goto fail;}
for(int i=0;i<VW*VH;i++)pixels[i*4+3]=255;
MUTEX_INIT();locked=1;
Image im={pixels,VW,VH,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};texture=LoadTextureFromImage(im);
if(!texture.id){snprintf(err,en,"Could not create video texture");goto fail;}SetTextureFilter(texture,TEXTURE_FILTER_BILINEAR);
a.video_callbacks(player,lock_cb,unlock_cb,display_cb,NULL);a.video_format(player,"RGBA",VW,VH,VW*4);active=2;if(a.play(player)){snprintf(err,en,"Video playback failed");goto fail;}return 1;
fail:media_close();return 0;}
void media_tick(void){if(active==1)UpdateMusicStream(music);else if(active==2){LOCK();if(dirty){UpdateTexture(texture,pixels);dirty=0;frame_ready=1;}UNLOCK();}}
int media_active(void){return active;}
int media_frame_ready(void){return frame_ready;}
Texture2D media_texture(void){return texture;}
int media_playing(void){return active==1?IsMusicStreamPlaying(music):active==2?a.is_playing(player):0;}
void media_toggle(void){if(!active)return;if(active==1){if(IsMusicStreamPlaying(music)){PauseMusicStream(music);paused=1;}else if(paused){ResumeMusicStream(music);paused=0;}else PlayMusicStream(music);}else if(a.is_playing(player))a.pause(player,1);else a.play(player);}
float media_duration(void){if(active==1)return GetMusicTimeLength(music);if(active==2){int64_t n=a.get_length(player);return n>0?(float)n/1000.f:0;}return 0;}
float media_position(void){if(active==1)return GetMusicTimePlayed(music);if(active==2){int64_t n=a.get_time(player);return n>0?(float)n/1000.f:0;}return 0;}
void media_seek(float f){float t=media_duration()*f;if(active==1)SeekMusicStream(music,t);else if(active==2)a.set_time(player,(int64_t)(t*1000.f));}
