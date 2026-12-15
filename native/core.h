#ifndef FSV_CORE_H
#define FSV_CORE_H
#include <stddef.h>
#include <stdint.h>
#define PATH_CAP 4096
#define SCAN_CAP 250000
typedef enum {F_DIR,FILE_NODE,LINK,OTHER} Kind;
typedef struct {char *name,*path;uint64_t size,mtime;int parent,first,last,next,depth,partial;Kind kind;} Node;
typedef struct {Node *nodes;int count,cap,partial;char root[PATH_CAP],error[256];int analysis;int (*stop)(void*);void (*progress)(void*,int);void *context;} Scan;
typedef struct {char user[256],host[256],path[PATH_CAP];unsigned port;} Remote;
typedef struct {float x,y,z,w,h,d;int node;float inner,outer,start,sweep;int segments;} Block;
enum {LAYOUT_MAP=0,LAYOUT_TREE=1,LAYOUT_RADIAL=2,LAYOUT_TOPOLOGY=3};
typedef struct Job Job;
int init_core(void);
void close_core(void);
const char *home_path(void);
int parse_remote(const char*,Remote*);
int parent_path(const char*,char*,size_t);
Scan *scan_path(const char*,int);
void scan_free(Scan*);
int find_node(Scan*,const char*);
float height(uint64_t,Kind,int);
int make_layout(Scan*,Block*,int,int,int,int);
Job *job_start(const char*,int);
int job_ready(Job*);
Scan *job_take(Job*);
Job *preview_start(const char*);
int preview_take(Job*,char*,size_t);
Job *image_start(const char*);
unsigned char *image_take(Job*,int*,char*,size_t);
int read_text(const char*,char*,size_t,char*,size_t);
int open_local(const char*);
int explorer_path(const Scan*,int,char*,size_t);
int open_directory(const char*);
typedef enum {OP_COPY=1,OP_MKDIR,OP_CREATE,OP_RENAME,OP_DELETE} FileOp;
Job *fileop_start(FileOp op,const char *source,const char *dest,Kind kind);
int fileop_take(Job*,char*,size_t);
Job *media_start(const char*);
unsigned char *media_take(Job*,int*,char*,size_t);
int file_operation(FileOp,const char*,const char*,Kind,char*,size_t);
#define PROFILE_CAP 8
int theme_load(void);
int theme_save(int id);
int profiles_load(char paths[PROFILE_CAP][PATH_CAP]);
int profile_save(const char *path,char *err,size_t en);
void size_text(uint64_t,char*,size_t);
int largest_children(const Scan *s,int parent,int *out,int cap);
void face_axes(float nx,float ny,float nz,float x,float y,float z,float *u,float *v);
uint8_t path_color_key(const char *path);
#endif
