#include "core.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"SFTP line %d: %s (%s)\n",__LINE__,#x,err);return 1;}}while(0)
int main(int argc,char**argv){char err[512]="";if(argc!=2)return 2;CHECK(init_core());char a[PATH_CAP],b[PATH_CAP],c[PATH_CAP],d[PATH_CAP],t[64];snprintf(a,sizeof a,"%s/input.txt",argv[1]);snprintf(b,sizeof b,"%s/upload.txt",argv[1]);snprintf(c,sizeof c,"%s/renamed.txt",argv[1]);snprintf(d,sizeof d,"%s/empty",argv[1]);Scan*s=scan_path(argv[1],100);CHECK(s&&s->count>=2);scan_free(s);CHECK(read_text(a,t,sizeof t,err,sizeof err));CHECK(!strcmp(t,"fixture\n"));CHECK(file_operation(OP_COPY,a,"sftp-downloaded.txt",FILE_NODE,err,sizeof err));CHECK(file_operation(OP_COPY,"sftp-downloaded.txt",b,FILE_NODE,err,sizeof err));CHECK(!file_operation(OP_COPY,"sftp-downloaded.txt",b,FILE_NODE,err,sizeof err));CHECK(file_operation(OP_RENAME,b,c,FILE_NODE,err,sizeof err));CHECK(file_operation(OP_MKDIR,d,NULL,F_DIR,err,sizeof err));CHECK(file_operation(OP_DELETE,d,NULL,F_DIR,err,sizeof err));CHECK(file_operation(OP_DELETE,c,NULL,FILE_NODE,err,sizeof err));remove("sftp-downloaded.txt");close_core();return 0;}
