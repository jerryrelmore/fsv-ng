#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
#include "core.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#ifdef _WIN32
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#define RMDIR(p) _rmdir(p)
#else
#include <sys/stat.h>
#include <unistd.h>
#define MKDIR(p) mkdir(p,0700)
#define RMDIR(p) rmdir(p)
#endif
#define CHECK(x) do { if(!(x)){fprintf(stderr,"Failed line %d: %s\n",__LINE__,#x);return 1;} } while(0)
int main(void){CHECK(init_core());Remote r;CHECK(parse_remote("sftp://alice@[::1]:2222/a b",&r));CHECK(r.port==2222&&!strcmp(r.host,"::1")&&!strcmp(r.path,"/a b"));CHECK(!parse_remote("sftp://alice:secret@host/x",&r));CHECK(!parse_remote("sftp://alice@host:99999/x",&r));char p[PATH_CAP];CHECK(parent_path("sftp://alice@host/a",p,sizeof p)&&!strcmp(p,"sftp://alice@host/"));CHECK(!parent_path("sftp://alice@host/",p,sizeof p));CHECK(height(1048576,FILE_NODE,0)>height(100,FILE_NODE,0));CHECK(height(0,FILE_NODE,0)>0);CHECK(height(1048576,F_DIR,0)<1);
CHECK(MKDIR("fsv-test-dir")==0);CHECK(MKDIR("fsv-test-dir/sub")==0);FILE*f=fopen("fsv-test-dir/sub/file.txt","wb");CHECK(f);fputs("hello",f);fclose(f);f=fopen("fsv-test-dir/a.txt","wb");CHECK(f);fputs("123",f);fclose(f);
Scan*s=scan_path("fsv-test-dir",100);CHECK(s&&s->count==4&&s->nodes[0].size==8&&!s->partial);
int rank[3];CHECK(largest_children(s,0,rank,3)==2);CHECK(!strcmp(s->nodes[rank[0]].name,"sub")&&s->nodes[rank[0]].size==5);CHECK(!strcmp(s->nodes[rank[1]].name,"a.txt"));CHECK(largest_children(s,0,rank,1)==1);CHECK(largest_children(s,rank[0],rank+1,2)==1);CHECK(!strcmp(s->nodes[rank[1]].name,"file.txt"));CHECK(largest_children(s,rank[1],rank,3)==0);
float u,v;face_axes(0,0,1,2,3,4,&u,&v);CHECK(u==2&&v==-3);face_axes(0,0,-1,2,3,4,&u,&v);CHECK(u==-2&&v==-3);face_axes(1,0,0,2,3,4,&u,&v);CHECK(u==-4&&v==-3);face_axes(-1,0,0,2,3,4,&u,&v);CHECK(u==4&&v==-3);face_axes(0,1,0,2,3,4,&u,&v);CHECK(u==2&&v==4);CHECK(path_color_key("folder/a")==path_color_key("folder/a"));
Block b[32];CHECK(make_layout(s,b,32,3,0,0)==4);CHECK(make_layout(s,b,32,3,1,0)==4);for(int i=0;i<4;i++)CHECK(b[i].w>0&&b[i].h>0&&b[i].d>0);scan_free(s);
s=scan_path("fsv-test-dir",2);CHECK(s&&s->count==2&&s->partial);scan_free(s);char txt[32],err[128];CHECK(read_text("fsv-test-dir/sub/file.txt",txt,sizeof txt,err,sizeof err)&&!strcmp(txt,"hello"));CHECK(!read_text("fsv-test-dir/sub",txt,sizeof txt,err,sizeof err));
int n=0;Job*ij=image_start("fsv-test-dir/sub/file.txt");CHECK(ij);unsigned char *bytes=image_take(ij,&n,err,sizeof err);CHECK(bytes&&n==5&&!memcmp(bytes,"hello",5));free(bytes);
CHECK(file_operation(OP_CREATE,"fsv-test-dir/new.txt",NULL,FILE_NODE,err,sizeof err));CHECK(!file_operation(OP_CREATE,"fsv-test-dir/new.txt",NULL,FILE_NODE,err,sizeof err));
CHECK(file_operation(OP_COPY,"fsv-test-dir/a.txt","fsv-test-dir/copy.txt",FILE_NODE,err,sizeof err));CHECK(!file_operation(OP_COPY,"fsv-test-dir/a.txt","fsv-test-dir/copy.txt",FILE_NODE,err,sizeof err));
CHECK(read_text("fsv-test-dir/copy.txt",txt,sizeof txt,err,sizeof err)&&!strcmp(txt,"123"));
CHECK(file_operation(OP_RENAME,"fsv-test-dir/copy.txt","fsv-test-dir/moved.txt",FILE_NODE,err,sizeof err));CHECK(!file_operation(OP_RENAME,"fsv-test-dir/moved.txt","fsv-test-dir/a.txt",FILE_NODE,err,sizeof err));
CHECK(!file_operation(OP_DELETE,"fsv-test-dir/sub",NULL,F_DIR,err,sizeof err));CHECK(file_operation(OP_MKDIR,"fsv-test-dir/empty",NULL,F_DIR,err,sizeof err));CHECK(file_operation(OP_DELETE,"fsv-test-dir/empty",NULL,F_DIR,err,sizeof err));
CHECK(file_operation(OP_DELETE,"fsv-test-dir/moved.txt",NULL,FILE_NODE,err,sizeof err));CHECK(file_operation(OP_DELETE,"fsv-test-dir/new.txt",NULL,FILE_NODE,err,sizeof err));
Job*j=job_start("fsv-test-dir",100);CHECK(j);s=job_take(j);CHECK(s&&s->count==4);scan_free(s);remove("fsv-test-dir/sub/file.txt");remove("fsv-test-dir/a.txt");RMDIR("fsv-test-dir/sub");
#ifdef _WIN32
CHECK(_putenv_s("USERPROFILE","fsv-test-dir")==0);
#else
CHECK(setenv("HOME","fsv-test-dir",1)==0);
#endif
CHECK(theme_load()==0);CHECK(theme_save(2));CHECK(theme_load()==2);CHECK(theme_save(1));CHECK(theme_load()==1);CHECK(theme_save(3));CHECK(theme_load()==3);CHECK(!theme_save(4));CHECK(theme_load()==3);remove("fsv-test-dir/.fsv-ng-theme");RMDIR("fsv-test-dir");close_core();puts("Native core checks passed.");return 0;}
