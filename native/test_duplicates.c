#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
#include "duplicates.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#define RMDIR(p) _rmdir(p)
#else
#include <sys/stat.h>
#include <unistd.h>
#define MKDIR(p) mkdir(p,0700)
#define RMDIR(p) rmdir(p)
#endif
#define CHECK(x) do{if(!(x)){fprintf(stderr,"Duplicates line %d: %s\n",__LINE__,#x);return 1;}}while(0)
static int write_file(const char*p,const char*s){FILE*f=fopen(p,"wb");if(!f)return 0;int ok=fwrite(s,1,strlen(s),f)==strlen(s);return !fclose(f)&&ok;}
static int lookup(DupResult*r,const char*p){char path[PATH_CAP];return dup_normalize_path(p,path)?dup_lookup(r,path):-1;}
static DupResult*run(const char*p,int cache){DupJob*j=dup_start(p,cache);return j?dup_take(j):NULL;}
int main(void){
 CHECK(init_core());char base[128];
#ifdef _WIN32
 snprintf(base,sizeof base,"dup-test-%lu",(unsigned long)GetCurrentProcessId());CHECK(!MKDIR(base));
#else
 snprintf(base,sizeof base,"dup-test-XXXXXX");CHECK(mkdtemp(base)!=NULL);
#endif
 char root[PATH_CAP],home[PATH_CAP],a[PATH_CAP],b[PATH_CAP],c[PATH_CAP],alias[PATH_CAP],pa[PATH_CAP],pb[PATH_CAP],pc[PATH_CAP],csv[PATH_CAP],json[PATH_CAP],cache[PATH_CAP],sub[PATH_CAP],extra[PATH_CAP];
 snprintf(root,sizeof root,"%s/root",base);snprintf(home,sizeof home,"%s/home",base);CHECK(!MKDIR(root)&&!MKDIR(home));
#ifdef _WIN32
 CHECK(!_putenv_s("USERPROFILE",home));
#else
 CHECK(!setenv("HOME",home,1));
#endif
 snprintf(a,sizeof a,"%s/A",root);snprintf(b,sizeof b,"%s/B",root);snprintf(c,sizeof c,"%s/C",root);
 CHECK(!MKDIR(a)&&!MKDIR(b)&&!MKDIR(c));
 snprintf(pa,sizeof pa,"%s/data.bin",a);snprintf(pb,sizeof pb,"%s/data.bin",b);snprintf(pc,sizeof pc,"%s/data.bin",c);
 CHECK(write_file(pa,"0123456789")&&write_file(pb,"0123456789")&&write_file(pc,"9876543210"));
 snprintf(alias,sizeof alias,"%s/hardlink.bin",root);
#ifdef _WIN32
 int hard=CreateHardLinkA(alias,pa,NULL)!=0;
#else
 int hard=link(pa,alias)==0;
#endif
 /* > rendering cap entries: the analysis is independent of the 1,800 blocks. */
 snprintf(sub,sizeof sub,"%s/many",root);CHECK(!MKDIR(sub));
 for(int i=0;i<1810;i++){snprintf(extra,sizeof extra,"%s/f%04d",sub,i);CHECK(write_file(extra,""));}
 DupResult*r=run(root,1);CHECK(r&&r->scan&&r->entries&&!r->partial&&r->files>=1813);
 int ia=lookup(r,pa),ib=lookup(r,pb),ic=lookup(r,pc),da=lookup(r,a),db=lookup(r,b);
 CHECK(ia>=0&&ib>=0&&ic>=0&&da>=0&&db>=0);CHECK(r->entries[ia].group>=0&&r->entries[ia].group==r->entries[ib].group&&r->entries[ic].group<0);
 CHECK(r->entries[da].group>=0&&r->entries[da].group==r->entries[db].group);CHECK(r->savings==10);
 if(hard){int id=lookup(r,alias);CHECK(id>=0&&(r->entries[id].flags&DUP_HARDLINK)&&!r->entries[id].waste);}
 char err[256];snprintf(csv,sizeof csv,"%s/report.csv",base);snprintf(json,sizeof json,"%s/report.json",base);CHECK(dup_export(r,csv,0,err,sizeof err));CHECK(!dup_export(r,csv,0,err,sizeof err));CHECK(dup_export(r,json,1,err,sizeof err));
 CHECK(write_file(pb,"CHANGED!!!"));DupJob*j=dup_action_start(r,ia,ib,DUP_REMOVE);CHECK(j&&!dup_action_take(j,err,sizeof err));CHECK(lookup(r,pb)>=0);
 dup_free(r);CHECK(write_file(pb,"0123456789"));
 r=run(root,1);CHECK(r&&!r->partial&&r->cache_hits>0&&r->savings==10);
 ia=lookup(r,pa);ib=lookup(r,pb);CHECK(ia>=0&&ib>=0);
 j=dup_action_start(r,ia,ib,DUP_REMOVE);CHECK(j&&dup_action_take(j,err,sizeof err));CHECK(fopen(pb,"rb")==NULL);
 dup_free(r);r=run(root,0);CHECK(r&&!r->partial&&r->savings==0);dup_free(r);
 /* A separately selected pair of roots is analyzed together. */
 CHECK(write_file(pb,"0123456789"));char roots[PATH_CAP*2+8];snprintf(roots,sizeof roots,"%s | %s",a,b);
 r=run(roots,0);CHECK(r&&!r->partial&&r->file_groups==1&&r->dir_groups==1&&r->savings==10);dup_free(r);
 remove(pa);remove(pb);remove(pc);if(hard)remove(alias);remove(csv);remove(json);
 for(int i=0;i<1810;i++){snprintf(extra,sizeof extra,"%s/f%04d",sub,i);remove(extra);}
 RMDIR(sub);RMDIR(a);RMDIR(b);RMDIR(c);RMDIR(root);
 snprintf(cache,sizeof cache,"%s/.fsv-ng-dupe-cache-v1",home);remove(cache);RMDIR(home);RMDIR(base);close_core();
 puts("Exact duplicates, directory trees, cache, hard links, multiple roots, exports and revalidated cleanup passed.");return 0;
}
