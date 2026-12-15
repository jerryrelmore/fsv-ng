/* Included by core.c: shares its audited SSH and local stream primitives.
 * The worker owns all scan and result data until joined. No GUI calls. */
#include "duplicates.h"
#ifdef __linux__
#include <sys/ioctl.h>
#include <linux/fs.h>
#endif
#define DUP_CHUNK 65536
#define DUP_HASH0 UINT64_C(14695981039346656037)
typedef struct {uint64_t dev,ino,size,mtime,ctime,links;} DStamp;
typedef struct {DStamp stamp;uint64_t sample,full;int valid,hashed,klass;} DMeta;
typedef struct {DStamp stamp;uint64_t sample,full;} DCache;
typedef struct {int node;uint64_t size,sample,full;const char *path;} DKey;
typedef struct {int parent,node;const char *name;} DChild;
#ifdef _WIN32
typedef volatile LONG DAtomic;
static int da_get(DAtomic *v){return (int)InterlockedCompareExchange(v,0,0);}
static void da_set(DAtomic *v,int x){InterlockedExchange(v,(LONG)x);}
#else
typedef atomic_int DAtomic;
static int da_get(DAtomic *v){return atomic_load(v);}
static void da_set(DAtomic *v,int x){atomic_store(v,x);}
#endif
struct DupJob{
 DAtomic cancel,ready,stage,done,total,scanned;
 int cache,action,ok,base,json;
 const DupResult *export_result;
 char *roots,*keep,*victim;DStamp keep_stamp,victim_stamp;
 char message[256];
 DupResult *result;
#ifdef _WIN32
 HANDLE thread;
#else
 pthread_t thread;
#endif
};
static void dphase(DupJob*j,int stage,int total){da_set(&j->stage,stage);da_set(&j->done,0);da_set(&j->total,total);}
static int dstop(void*p){return da_get(&((DupJob*)p)->cancel);}
static void dprogress(void*p,int n){DupJob*j=p;da_set(&j->scanned,j->base+n);}
static uint64_t dadd(uint64_t a,uint64_t b){return UINT64_MAX-a<b?UINT64_MAX:a+b;}
static uint64_t dhash(uint64_t h,const void*p,size_t n){const unsigned char*b=p;for(size_t i=0;i<n;i++){h^=b[i];h*=UINT64_C(1099511628211);}return h;}
static int dremote(const char*p){return !strncmp(p,"sftp://",7);}
static int dstamp_cmp(const DStamp*a,const DStamp*b){
 const uint64_t x[]={a->dev,a->ino,a->size,a->mtime,a->ctime,a->links},y[]={b->dev,b->ino,b->size,b->mtime,b->ctime,b->links};
 for(int i=0;i<6;i++)if(x[i]!=y[i])return x[i]<y[i]?-1:1;return 0;
}
static int dsame(DStamp*a,DStamp*b){return !dstamp_cmp(a,b);}
static int didentical(DStamp*a,DStamp*b){return a->links&&b->links&&a->dev==b->dev&&a->ino==b->ino;}
#ifndef _WIN32
static void dstat(const struct stat*s,DStamp*d){
 *d=(DStamp){(uint64_t)s->st_dev,(uint64_t)s->st_ino,(uint64_t)s->st_size,
  (uint64_t)s->st_mtim.tv_sec*UINT64_C(1000000000)+(uint64_t)s->st_mtim.tv_nsec,
  (uint64_t)s->st_ctim.tv_sec*UINT64_C(1000000000)+(uint64_t)s->st_ctim.tv_nsec,(uint64_t)s->st_nlink};
}
#endif
static int dhandle_stamp(Stream*t,DStamp*d){
 if(t->remote){LIBSSH2_SFTP_ATTRIBUTES a={0};if(libssh2_sftp_fstat(t->h,&a)||!(a.flags&LIBSSH2_SFTP_ATTR_SIZE)||!(a.flags&LIBSSH2_SFTP_ATTR_ACMODTIME))return 0;
  if((a.flags&LIBSSH2_SFTP_ATTR_PERMISSIONS)&&remote_kind(a.permissions)!=FILE_NODE)return 0;
  *d=(DStamp){0,0,(uint64_t)a.filesize,(uint64_t)a.mtime,0,0};return 1;
 }
#ifdef _WIN32
 BY_HANDLE_FILE_INFORMATION a;FILE_BASIC_INFO b;
 if(!GetFileInformationByHandle(t->local,&a)||!GetFileInformationByHandleEx(t->local,FileBasicInfo,&b,sizeof b)||a.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))return 0;
 *d=(DStamp){a.dwVolumeSerialNumber,((uint64_t)a.nFileIndexHigh<<32)|a.nFileIndexLow,((uint64_t)a.nFileSizeHigh<<32)|a.nFileSizeLow,(uint64_t)b.LastWriteTime.QuadPart,(uint64_t)b.ChangeTime.QuadPart,a.nNumberOfLinks};return 1;
#else
 struct stat s;if(fstat(t->local,&s)||!S_ISREG(s.st_mode))return 0;dstat(&s,d);return 1;
#endif
}
static int dpath_stamp(const char*p,DStamp*d){
 if(dremote(p))return 0;
#ifdef _WIN32
 Stream t;char err[128];if(!stream_open(&t,p,0,err,sizeof err))return 0;int ok=dhandle_stamp(&t,d);stream_close(&t);return ok;
#else
 struct stat s;if(lstat(p,&s)||!S_ISREG(s.st_mode))return 0;dstat(&s,d);return 1;
#endif
}
static int dopen(Stream*t,const char*p,DStamp*expected){
 char err[128];if(!stream_open(t,p,0,err,sizeof err))return 0;DStamp now;
 if(!dhandle_stamp(t,&now)||!dsame(&now,expected)){stream_close(t);return 0;}return 1;
}
static int dfinish(Stream*t,DStamp*expected){
 DStamp now;int ok=dhandle_stamp(t,&now)&&dsame(&now,expected);return stream_close(t)&&ok;
}
static int dseek(Stream*t,uint64_t at){
 if(t->remote){libssh2_sftp_seek64(t->h,at);return 1;}
#ifdef _WIN32
 LARGE_INTEGER k;k.QuadPart=(LONGLONG)at;return SetFilePointerEx(t->local,k,NULL,FILE_BEGIN)!=0;
#else
 return lseek(t->local,(off_t)at,SEEK_SET)!=(off_t)-1;
#endif
}
static int dread(DupJob*j,Stream*t,char*b,int n,uint64_t *read_bytes){
 int got=0;while(got<n&&!dstop(j)){int k=stream_read(t,b+got,n-got);if(k<=0)return 0;got+=k;if(read_bytes)*read_bytes=dadd(*read_bytes,(uint64_t)k);}return got==n;
}
static int dhash_file(DupJob*j,const char*p,DMeta*m,int full,uint64_t*bytes){
 Stream t;if(!dopen(&t,p,&m->stamp))return 0;char buf[DUP_CHUNK];uint64_t h=DUP_HASH0,remain=m->stamp.size;int ok=1;
 if(!full){
  int n=(int)(remain<DUP_CHUNK?remain:DUP_CHUNK);if(!dread(j,&t,buf,n,bytes))ok=0;else h=dhash(h,buf,n);
  if(ok&&remain>DUP_CHUNK){uint64_t tail=remain-DUP_CHUNK;if(tail<DUP_CHUNK)tail=DUP_CHUNK;n=(int)(remain-tail);
   if(!dseek(&t,tail)||!dread(j,&t,buf,n,bytes))ok=0;else h=dhash(h,buf,n);}
 }else{
  while(remain&&ok&&!dstop(j)){int n=(int)(remain<DUP_CHUNK?remain:DUP_CHUNK);ok=dread(j,&t,buf,n,bytes);if(ok){h=dhash(h,buf,n);remain-=n;}}
  if(remain)ok=0;if(ok&&stream_read(&t,buf,1)!=0)ok=0;
 }
 int stable=dfinish(&t,&m->stamp);if(!ok||!stable||dstop(j))return 0;
 if(full){m->full=h;m->hashed=1;}else m->sample=h;
 return 1;
}
/* Returns 1 for equal, 0 for different, -1 for unstable/unreadable.
 * Hashes are only candidate filters. Every reported group is byte verified. */
static int dequal(DupJob*j,const char*a,DStamp*sa,const char*b,DStamp*sb,uint64_t*bytes){
 if(sa->size!=sb->size)return 0;
 Stream x,y;if(!dopen(&x,a,sa))return -1;
 if(!dopen(&y,b,sb)){stream_close(&x);return -1;}
 int ok=1;char u[DUP_CHUNK],v[DUP_CHUNK];uint64_t remain=sa->size;
 while(remain&&ok==1&&!dstop(j)){int n=(int)(remain<DUP_CHUNK?remain:DUP_CHUNK);
  if(!dread(j,&x,u,n,bytes)||!dread(j,&y,v,n,bytes))ok=-1;else if(memcmp(u,v,n))ok=0;remain-=n;}
 if(ok==1&&(!remain)&&(stream_read(&x,u,1)!=0||stream_read(&y,v,1)!=0))ok=-1;
 int sx=dfinish(&x,sa),sy=dfinish(&y,sb);if(!sx||!sy||dstop(j))return -1;return ok;
}
static int dkey_size(const void*a,const void*b){const DKey*x=a,*y=b;if(x->size!=y->size)return x->size<y->size?-1:1;return strcmp(x->path,y->path);}
static int dkey_hash(const void*a,const void*b){const DKey*x=a,*y=b;if(x->size!=y->size)return x->size<y->size?-1:1;if(x->sample!=y->sample)return x->sample<y->sample?-1:1;if(x->full!=y->full)return x->full<y->full?-1:1;return strcmp(x->path,y->path);}
static int dcache_cmp(const void*a,const void*b){return dstamp_cmp(&((const DCache*)a)->stamp,&((const DCache*)b)->stamp);}
static int dcache_path(char*p,size_t n){return join(p,n,home_path(),".fsv-ng-dupe-cache-v1");}
static FILE*dfile(const char*p,const char*mode){
#ifdef _WIN32
 wchar_t w[PATH_CAP],m[16];if(!wide(p,w,PATH_CAP)||!wide(mode,m,16))return NULL;return _wfopen(w,m);
#else
 return fopen(p,mode);
#endif
}
static DCache*dcache_load(int*n){
 *n=0;char path[PATH_CAP];if(!dcache_path(path,sizeof path))return NULL;
 FILE*f=dfile(path,"rb");if(!f)return NULL;char magic[8];uint64_t count=0;DCache*c=NULL;
 if(fread(magic,1,8,f)==8&&!memcmp(magic,"FSVDUP01",8)&&fread(&count,sizeof count,1,f)==1&&count<=4000000&&count>0){
  c=malloc((size_t)count*sizeof *c);if(c&&fread(c,sizeof *c,(size_t)count,f)==count){*n=(int)count;qsort(c,(size_t)*n,sizeof *c,dcache_cmp);}else{free(c);c=NULL;}
 }fclose(f);return c;
}
static void dcache_save(DupJob*j,DupResult*r,DMeta*m){
 if(!j->cache||dstop(j))return;
 uint64_t count=0;for(int i=0;i<r->scan->count;i++)if(m[i].hashed&&m[i].valid&&m[i].stamp.links)count++;
 if(count>4000000)return;
 char path[PATH_CAP],tmp[PATH_CAP];if(!dcache_path(path,sizeof path))return;
#ifdef _WIN32
 if(snprintf(tmp,sizeof tmp,"%s.%lu.tmp",path,(unsigned long)GetCurrentProcessId())>=(int)sizeof tmp)return;
 FILE*f=dfile(tmp,"wbx");
#else
 if(snprintf(tmp,sizeof tmp,"%s.XXXXXX",path)>=(int)sizeof tmp)return;int fd=mkstemp(tmp);if(fd<0)return;FILE*f=fdopen(fd,"wb");if(!f){close(fd);unlink(tmp);return;}
#endif
 if(!f)return;int ok=fwrite("FSVDUP01",1,8,f)==8&&fwrite(&count,sizeof count,1,f)==1;
 for(int i=0;i<r->scan->count&&ok&&!dstop(j);i++)if(m[i].hashed&&m[i].valid&&m[i].stamp.links){DCache c={m[i].stamp,m[i].sample,m[i].full};ok=fwrite(&c,sizeof c,1,f)==1;}
 if(fclose(f))ok=0;if(dstop(j))ok=0;
#ifdef _WIN32
 wchar_t a[PATH_CAP],b[PATH_CAP];if(wide(tmp,a,PATH_CAP)&&wide(path,b,PATH_CAP)){if(!ok||!MoveFileExW(a,b,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))DeleteFileW(a);}
#else
 if(!ok||rename(tmp,path))unlink(tmp);
#endif
}
static void dinvalid(DupResult*r,DMeta*m,int i){if(m[i].valid){m[i].valid=0;m[i].klass=0;r->entries[i].flags|=DUP_UNREADABLE;r->skipped++;r->partial=1;}}
static int dnormal_root(const char*p,char*out){
 if(dremote(p)){Remote rem;return parse_remote(p,&rem)&&cp(out,PATH_CAP,p);}
#ifdef _WIN32
 wchar_t w[PATH_CAP],full[PATH_CAP];if(!wide(p,w,PATH_CAP))return 0;DWORD n=GetFullPathNameW(w,PATH_CAP,full,NULL);return n&&n<PATH_CAP&&narrow(full,out,PATH_CAP);
#else
 char *full=realpath(p,NULL);if(!full)return 0;int ok=cp(out,PATH_CAP,full);free(full);return ok;
#endif
}
int dup_normalize_path(const char*p,char out[PATH_CAP]){return p&&*p&&dnormal_root(p,out);}
static int doverlap(const char*a,const char*b){
 size_t n=strlen(a),m=strlen(b);if(n>m)return doverlap(b,a);
#ifdef _WIN32
 if(_strnicmp(a,b,n))return 0;
#else
 if(strncmp(a,b,n))return 0;
#endif
 return n==m||a[n-1]=='/'||a[n-1]=='\\'||b[n]=='/'||b[n]=='\\';
}
static Scan*dscan(DupJob*j,DupResult*r){
 Scan*all=calloc(1,sizeof *all);if(!all)return NULL;
 char *roots=DUP(j->roots),*at=roots;char **seen=NULL;int count=0;
 if(!roots){free(all);return NULL;}
 while(at&&*at&&!dstop(j)){
  char *next=strstr(at," | ");if(next){*next=0;next+=3;}
  char root[PATH_CAP];if(!dnormal_root(at,root)){r->partial=1;snprintf(r->error,sizeof r->error,"Invalid or inaccessible analysis root.");at=next;continue;}
  int duplicate=0;for(int i=0;i<count;i++)if(doverlap(seen[i],root))duplicate=1;
  if(duplicate){r->partial=1;snprintf(r->error,sizeof r->error,"Overlapping roots skipped; choose non-overlapping locations.");at=next;continue;}
  char **grow=realloc(seen,(size_t)(count+1)*sizeof *seen);if(!grow){r->partial=1;break;}seen=grow;seen[count]=DUP(root);if(!seen[count]){r->partial=1;break;}count++;
  Scan*s=calloc(1,sizeof *s);if(!s){r->partial=1;break;}s->cap=4096;s->nodes=calloc((size_t)s->cap,sizeof(Node));if(!s->nodes){free(s);r->partial=1;break;}
  s->analysis=1;s->stop=dstop;s->progress=dprogress;s->context=j;cp(s->root,sizeof s->root,root);j->base=all->count;
  if(dremote(root)){Remote rem;if(parse_remote(root,&rem))remote(s,&rem);}else local(s);
  if(s->partial||!s->count){r->partial=1;if(*s->error)snprintf(r->error,sizeof r->error,"%s",s->error);}
  if(s->count>INT_MAX-all->count){scan_free(s);r->partial=1;break;}
  if(s->count){
   Node *p=realloc(all->nodes,(size_t)(all->count+s->count)*sizeof *p);if(!p){scan_free(s);r->partial=1;break;}all->nodes=p;
   int off=all->count;for(int i=0;i<s->count;i++){Node v=s->nodes[i];if(v.parent>=0)v.parent+=off;if(v.first>=0)v.first+=off;if(v.last>=0)v.last+=off;if(v.next>=0)v.next+=off;p[off+i]=v;}
   all->count+=s->count;free(s->nodes);free(s);
  }else scan_free(s);
  at=next;
 }
 for(int i=0;i<count;i++)free(seen[i]);free(seen);free(roots);
 for(int i=all->count-1;i>=0;i--){Node*v=all->nodes+i;if(v->parent>=0){Node*p=all->nodes+v->parent;p->size=dadd(p->size,v->size);if(v->partial)p->partial=1;}}
 return all;
}
static int dchild_cmp(const void*a,const void*b){const DChild*x=a,*y=b;if(x->parent!=y->parent)return x->parent<y->parent?-1:1;return strcmp(x->name,y->name);}
typedef struct {uint64_t hash;int node,next;} DDir;
static int ddir_equal(DChild*child,int*start,int*len,DMeta*m,int a,int b){
 if(len[a]!=len[b])return 0;for(int i=0;i<len[a];i++){DChild*x=child+start[a]+i,*y=child+start[b]+i;if(strcmp(x->name,y->name)||m[x->node].klass!=m[y->node].klass)return 0;}return 1;
}
static int ddir_classes(DupJob*j,DupResult*r,DMeta*m){
 int n=r->scan->count;Node*v=r->scan->nodes;
 DChild*c=malloc((size_t)n*sizeof *c);int *first=calloc((size_t)n,sizeof *first),*len=calloc((size_t)n,sizeof *len),*bucket=malloc((size_t)n*sizeof *bucket);
 DDir*dir=malloc((size_t)n*sizeof *dir);
 if(!c||!first||!len||!bucket||!dir){free(c);free(first);free(len);free(bucket);free(dir);return 0;}
 int k=0,used=0;for(int i=0;i<n;i++){bucket[i]=-1;if(v[i].parent>=0)c[k++]=(DChild){v[i].parent,i,v[i].name};}
 qsort(c,(size_t)k,sizeof *c,dchild_cmp);for(int i=0;i<k;i++){int p=c[i].parent;if(!len[p])first[p]=i;len[p]++;}
 dphase(j,DUP_DIRECTORIES,n);
 for(int i=n-1;i>=0&&!dstop(j);i--){
  if(v[i].kind==F_DIR&&!v[i].partial){
   int ok=1;uint64_t h=DUP_HASH0;
   for(int t=0;t<len[i];t++){DChild*q=c+first[i]+t;int cls=m[q->node].klass;if(!cls){ok=0;break;}h=dhash(h,q->name,strlen(q->name)+1);h=dhash(h,&cls,sizeof cls);}
   if(ok){int slot=(int)(h%(uint64_t)n),match=-1;for(int t=bucket[slot];t>=0;t=dir[t].next)if(dir[t].hash==h&&ddir_equal(c,first,len,m,i,dir[t].node)){match=dir[t].node;break;}
    if(match>=0)m[i].klass=m[match].klass;else{m[i].klass=i+1;dir[used]=(DDir){h,i,bucket[slot]};bucket[slot]=used++;}
   }
  }da_set(&j->done,n-i);
 }
 free(c);free(first);free(len);free(bucket);free(dir);return !dstop(j);
}
/* A repeated inode may be visible through a bind mount even when nlink is 1.
 * Protect every observed alias and exclude its identity from reclaim totals. */
typedef struct {uint64_t dev,ino;int node;} DIdentity;
static int didentity_cmp(const void*a,const void*b){const DIdentity*x=a,*y=b;
 if(x->dev!=y->dev)return x->dev<y->dev?-1:1;if(x->ino!=y->ino)return x->ino<y->ino?-1:1;return x->node-y->node;
}
static int dprotect_aliases(DupResult*r,DMeta*m){
 int n=r->scan->count,k=0;DIdentity*ids=malloc((size_t)n*sizeof *ids);if(!ids)return 0;
 for(int i=0;i<n;i++)if(m[i].valid&&m[i].stamp.links)ids[k++]=(DIdentity){m[i].stamp.dev,m[i].stamp.ino,i};
 qsort(ids,(size_t)k,sizeof *ids,didentity_cmp);
 for(int i=0;i<k;){int e=i+1;while(e<k&&ids[e].dev==ids[i].dev&&ids[e].ino==ids[i].ino)e++;if(e-i>1)for(int t=i;t<e;t++)r->entries[ids[t].node].flags|=DUP_HARDLINK;i=e;}
 free(ids);return 1;
}
typedef struct {int node,klass;const char*path;} DClass;
static int dclass_cmp(const void*a,const void*b){const DClass*x=a,*y=b;if(x->klass!=y->klass)return x->klass<y->klass?-1:1;return strcmp(x->path,y->path);}
typedef struct {int node;const char*path;} DPath;
static int dpath_order(const char*a,const char*b){
#ifdef _WIN32
 if(!dremote(a)&&!dremote(b)){while(*a&&*b){unsigned char x=*a++,y=*b++;if(x=='\\')x='/';if(y=='\\')y='/';if(x!=y)return x<y?-1:1;}return (unsigned char)*a-(unsigned char)*b;}
#endif
 return strcmp(a,b);
}
static int dpath_cmp(const void*a,const void*b){return dpath_order(((const DPath*)a)->path,((const DPath*)b)->path);}
static int dgroups(DupResult*r,DMeta*m){
 if(!dprotect_aliases(r,m))return 0;
 int n=r->scan->count;Node*v=r->scan->nodes;DClass*cl=malloc((size_t)n*sizeof *cl);DPath*paths=malloc((size_t)n*sizeof *paths);
 r->groups=calloc((size_t)(n/2+1),sizeof *r->groups);r->members=malloc((size_t)n*sizeof *r->members);r->path_index=malloc((size_t)n*sizeof *r->path_index);
 if(!cl||!paths||!r->groups||!r->members||!r->path_index){free(cl);free(paths);return 0;}
 int k=0;for(int i=0;i<n;i++){paths[i]=(DPath){i,v[i].path};if(m[i].klass)cl[k++]=(DClass){i,m[i].klass,v[i].path};}
 qsort(paths,(size_t)n,sizeof *paths,dpath_cmp);for(int i=0;i<n;i++)r->path_index[i]=paths[i].node;free(paths);
 qsort(cl,(size_t)k,sizeof *cl,dclass_cmp);
 for(int i=0;i<k;){int end=i+1;while(end<k&&cl[end].klass==cl[i].klass)end++;
  if(end-i>=2){
   int g=r->group_count++,keeper=-1;DupGroup*q=r->groups+g;int first=cl[i].node;
   q->first=r->member_count;q->count=end-i;q->kind=v[first].kind;q->size=v[first].size;
   if(q->kind==F_DIR)r->dir_groups++;else{
    r->file_groups++;
    /* Prefer a local hard-linked entry as a keeper, otherwise first local
       regular file. Remote identities are not available through SFTP. */
    for(int t=i;t<end;t++){int id=cl[t].node;if(m[id].stamp.links&&(r->entries[id].flags&DUP_HARDLINK)){keeper=id;break;}if(keeper<0&&m[id].stamp.links)keeper=id;}
   }
   if(keeper<0)keeper=first;r->entries[keeper].flags|=DUP_KEEPER;
   for(int t=i;t<end;t++){int id=cl[t].node;r->members[r->member_count++]=id;r->entries[id].group=g;if(dremote(v[id].path))r->entries[id].flags|=DUP_REMOTE;
    if(q->kind==FILE_NODE&&id!=keeper&&m[id].stamp.links==1&&!(r->entries[id].flags&DUP_HARDLINK)&&!didentical(&m[id].stamp,&m[keeper].stamp)){r->entries[id].flags|=DUP_RECLAIM;r->entries[id].waste=v[id].size;q->savings=dadd(q->savings,v[id].size);}
   }
   r->savings=dadd(r->savings,q->savings);
  }i=end;
 }
 for(int i=n-1;i>=0;i--)if(v[i].parent>=0)r->entries[v[i].parent].waste=dadd(r->entries[v[i].parent].waste,r->entries[i].waste);
 free(cl);return 1;
}
static DupResult*dscan_run(DupJob*j){
 DupResult*r=calloc(1,sizeof *r);if(!r)return NULL;
 dphase(j,DUP_ENUM,0);r->scan=dscan(j,r);if(!r->scan||!r->scan->count){if(!*r->error)snprintf(r->error,sizeof r->error,"No readable entries found.");r->partial=1;goto end;}
 int n=r->scan->count;Node*v=r->scan->nodes;DMeta*m=calloc((size_t)n,sizeof *m);DKey*key=malloc((size_t)n*sizeof *key);r->entries=calloc((size_t)n,sizeof *r->entries);r->private_data=m;
 if(!m||!key||!r->entries){free(key);snprintf(r->error,sizeof r->error,"Insufficient memory for analysis.");r->partial=1;goto end;}
 for(int i=0;i<n;i++)r->entries[i].group=-1;
 int cn=0;DCache*cache=j->cache?dcache_load(&cn):NULL;
 dphase(j,DUP_METADATA,n);int k=0;char own_cache[PATH_CAP],cache_absolute[PATH_CAP]="";if(dcache_path(own_cache,sizeof own_cache))dnormal_root(own_cache,cache_absolute);
 for(int i=0;i<n&&!dstop(j);i++){
  da_set(&j->done,i+1);if(v[i].kind!=FILE_NODE)continue;
  r->files++;DMeta*d=m+i;int ok=0;
  if(*cache_absolute&&!dpath_order(v[i].path,cache_absolute)){r->entries[i].flags|=DUP_UNREADABLE;continue;}
  if(dremote(v[i].path)){r->entries[i].flags|=DUP_REMOTE;d->stamp=(DStamp){0,0,v[i].size,v[i].mtime,0,0};ok=1;}
  else ok=dpath_stamp(v[i].path,&d->stamp)&&d->stamp.size==v[i].size;
  if(!ok){r->entries[i].flags|=DUP_UNREADABLE;r->skipped++;r->partial=1;continue;}
  d->valid=1;d->klass=i+1;if(d->stamp.links>1)r->entries[i].flags|=DUP_HARDLINK;
  r->logical_bytes=dadd(r->logical_bytes,v[i].size);
  key[k++]=(DKey){i,v[i].size,0,0,v[i].path};
 }
 qsort(key,(size_t)k,sizeof *key,dkey_size);
 dphase(j,DUP_SAMPLE,k);int p=0;
 for(int i=0;i<k&&!dstop(j);){int e=i+1;while(e<k&&key[e].size==key[i].size)e++;
  if(e-i>1)for(int t=i;t<e&&!dstop(j);t++){int id=key[t].node;DMeta*d=m+id;DCache query={0};query.stamp=d->stamp;
   DCache*hit=cache&&d->stamp.links?bsearch(&query,cache,(size_t)cn,sizeof *cache,dcache_cmp):NULL;
   if(hit){d->sample=hit->sample;d->full=hit->full;d->hashed=1;r->cache_hits++;}
   else if(!dhash_file(j,v[id].path,d,0,&r->bytes_read)){dinvalid(r,m,id);continue;}
   key[p]=key[t];key[p].sample=d->sample;key[p].full=0;p++;
  }i=e;da_set(&j->done,i);
 }free(cache);
 qsort(key,(size_t)p,sizeof *key,dkey_hash);
 dphase(j,DUP_HASH,p);int f=0;
 for(int i=0;i<p&&!dstop(j);){int e=i+1;while(e<p&&key[e].size==key[i].size&&key[e].sample==key[i].sample)e++;
  if(e-i>1)for(int t=i;t<e&&!dstop(j);t++){int id=key[t].node;DMeta*d=m+id;
   if(!d->hashed&&!dhash_file(j,v[id].path,d,1,&r->bytes_read)){dinvalid(r,m,id);continue;}
   key[f]=key[t];key[f].full=d->full;f++;
  }i=e;da_set(&j->done,i);
 }
 qsort(key,(size_t)f,sizeof *key,dkey_hash);dphase(j,DUP_VERIFY,f);
 /* Distinct equal-hash classes are verified separately even in a collision.
    Stable representative rechecks prevent a failed compare from creating
    a false-positive group. */
 for(int i=0;i<f&&!dstop(j);){int e=i+1;while(e<f&&key[e].size==key[i].size&&key[e].sample==key[i].sample&&key[e].full==key[i].full)e++;
  for(int t=i;t<e&&!dstop(j);t++){
   int id=key[t].node;if(!m[id].valid)continue;
   for(int u=i;u<t&&!dstop(j);u++){int rep=key[u].node;if(!m[rep].valid||m[rep].klass!=rep+1)continue;
    int same=dequal(j,v[rep].path,&m[rep].stamp,v[id].path,&m[id].stamp,&r->bytes_read);
    if(same==1){m[id].klass=rep+1;break;}
    if(same<0){dinvalid(r,m,id);break;}
   }
  }i=e;da_set(&j->done,i);
 }
 free(key);
 /* Revalidate local identities after verification; invalidate the entire
    representative's class if its keeper changed. Remote comparisons
    validate size/mtime on each open but SFTP has no stable inode ID. */
 for(int i=0;i<n&&!dstop(j);i++)if(m[i].valid&&m[i].stamp.links){DStamp now;if(!dpath_stamp(v[i].path,&now)||!dsame(&now,&m[i].stamp))dinvalid(r,m,i);}
 for(int i=0;i<n;i++)if(m[i].klass&&!m[m[i].klass-1].valid)dinvalid(r,m,i);
 if(!dstop(j)){
  if(!ddir_classes(j,r,m)){r->partial=1;snprintf(r->error,sizeof r->error,"Directory analysis incomplete.");}
  if(!dstop(j)&&!dgroups(r,m)){r->partial=1;snprintf(r->error,sizeof r->error,"Insufficient memory for results.");free(r->groups);r->groups=NULL;free(r->members);r->members=NULL;free(r->path_index);r->path_index=NULL;r->group_count=r->member_count=0;}
  dcache_save(j,r,m);
 }
end:r->canceled=dstop(j);if(r->canceled)r->partial=1;return r;
}
void dup_free(DupResult*r){if(r){scan_free(r->scan);free(r->entries);free(r->groups);free(r->members);free(r->path_index);free(r->private_data);free(r);}}
int dup_lookup(const DupResult*r,const char*p){
 if(!r||!r->path_index||!p)return -1;int lo=0,hi=r->scan->count;
 while(lo<hi){int mid=lo+(hi-lo)/2,id=r->path_index[mid],c=dpath_order(r->scan->nodes[id].path,p);if(c<0)lo=mid+1;else if(c>0)hi=mid;else return id;}return -1;
}
static void daction_run(DupJob*j){
 dphase(j,DUP_ACTION,0);char*msg=j->message;
 if(j->action==DUP_EXPORT){if(!dstop(j))j->ok=dup_export(j->export_result,j->victim,j->json,msg,256);return;}
 if(dremote(j->keep)||dremote(j->victim)||!safe_local_write_path(j->keep)||!safe_local_write_path(j->victim)){snprintf(msg,256,"Cleanup requires local regular files.");return;}
 if(j->victim_stamp.links!=1||!j->keep_stamp.links||didentical(&j->keep_stamp,&j->victim_stamp)){snprintf(msg,256,"Refused: hard-linked or unidentified victim.");return;}
 if(dequal(j,j->keep,&j->keep_stamp,j->victim,&j->victim_stamp,NULL)!=1){snprintf(msg,256,"Files changed, differ, or cannot be read. Rescan before cleanup.");return;}
 DStamp a,b;if(dstop(j)||!dpath_stamp(j->keep,&a)||!dpath_stamp(j->victim,&b)||!dsame(&a,&j->keep_stamp)||!dsame(&b,&j->victim_stamp)){snprintf(msg,256,"Files changed or cleanup canceled.");return;}
 if(j->action==DUP_REMOVE){
#ifdef _WIN32
  /* Delete by verified handle, not by an unvalidated replacement path. */
  wchar_t w[PATH_CAP];if(!wide(j->victim,w,PATH_CAP))return;
  Stream t={0};t.local=CreateFileW(w,DELETE|GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,NULL);
  if(t.local!=INVALID_HANDLE_VALUE){DStamp now;FILE_DISPOSITION_INFO info={TRUE};if(dhandle_stamp(&t,&now)&&dsame(&now,&j->victim_stamp)&&!dstop(j))j->ok=SetFileInformationByHandle(t.local,FileDispositionInfo,&info,sizeof info)!=0;CloseHandle(t.local);}
#else
  if(!dstop(j))j->ok=unlink(j->victim)==0;
#endif
  snprintf(msg,256,j->ok?"Duplicate removed. Rescan to refresh analysis.":"Removal failed or was canceled.");
 }else{
#ifdef __linux__
  if(a.dev!=b.dev||!a.size){snprintf(msg,256,"Extent deduplication requires nonempty files on the same filesystem.");return;}
  Stream src;if(!dopen(&src,j->keep,&j->keep_stamp)){snprintf(msg,256,"Keeper changed.");return;}
  int fd=open(j->victim,O_RDWR|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK);struct stat st;DStamp now;
  if(fd<0||fstat(fd,&st)||!S_ISREG(st.st_mode)){if(fd>=0)close(fd);stream_close(&src);snprintf(msg,256,"Cannot open destination for extent sharing.");return;}
  dstat(&st,&now);
  struct file_dedupe_range *range=calloc(1,sizeof *range+sizeof(struct file_dedupe_range_info));
  if(range&&dsame(&now,&j->victim_stamp)&&!dstop(j)){
   range->src_length=a.size;range->dest_count=1;range->info[0].dest_fd=fd;
   if(ioctl(src.local,FIDEDUPERANGE,range)==0&&range->info[0].status==FILE_DEDUPE_RANGE_SAME&&range->info[0].bytes_deduped>0){j->ok=1;snprintf(msg,256,"Kernel shared %" PRIu64 " bytes; names and metadata retained.",(uint64_t)range->info[0].bytes_deduped);}
  }free(range);close(fd);stream_close(&src);
  if(!j->ok)snprintf(msg,256,"Extent sharing refused or unsupported by this filesystem.");
#else
  snprintf(msg,256,"Extent sharing is supported only on compatible Linux filesystems.");
#endif
 }
}
#ifdef _WIN32
static DWORD WINAPI dup_worker(LPVOID arg){DupJob*j=arg;if(j->action)daction_run(j);else j->result=dscan_run(j);da_set(&j->stage,DUP_FINISHED);da_set(&j->ready,1);return 0;}
#else
static void*dup_worker(void*arg){DupJob*j=arg;if(j->action)daction_run(j);else j->result=dscan_run(j);da_set(&j->stage,DUP_FINISHED);da_set(&j->ready,1);return NULL;}
#endif
static void djob_free(DupJob*j){free(j->roots);free(j->keep);free(j->victim);free(j);}
static DupJob*dlaunch(DupJob*j){
#ifndef _WIN32
 atomic_init(&j->cancel,0);atomic_init(&j->ready,0);atomic_init(&j->stage,0);atomic_init(&j->done,0);atomic_init(&j->total,0);atomic_init(&j->scanned,0);
 if(pthread_create(&j->thread,NULL,dup_worker,j)){djob_free(j);return NULL;}
#else
 j->thread=CreateThread(NULL,0,dup_worker,j,0,NULL);if(!j->thread){djob_free(j);return NULL;}
#endif
 return j;
}
DupJob*dup_start(const char*roots,int use_cache){
 if(!roots||!*roots)return NULL;DupJob*j=calloc(1,sizeof *j);if(!j)return NULL;j->roots=DUP(roots);j->cache=use_cache;if(!j->roots){djob_free(j);return NULL;}return dlaunch(j);
}
DupJob*dup_action_start(const DupResult*r,int keeper,int victim,int action){
 if(!r||!r->entries||!r->private_data||r->canceled||keeper<0||victim<0||keeper>=r->scan->count||victim>=r->scan->count||keeper==victim)return NULL;
 int g=r->entries[keeper].group;if(g<0||g!=r->entries[victim].group||r->groups[g].kind!=FILE_NODE)return NULL;
 if(action!=DUP_REMOVE&&action!=DUP_SHARE_EXTENTS)return NULL;DMeta*m=r->private_data;
 if(!m[keeper].stamp.links||m[victim].stamp.links!=1||(r->entries[victim].flags&DUP_HARDLINK)||didentical(&m[keeper].stamp,&m[victim].stamp))return NULL;
 DupJob*j=calloc(1,sizeof *j);if(!j)return NULL;j->keep=DUP(r->scan->nodes[keeper].path);j->victim=DUP(r->scan->nodes[victim].path);j->keep_stamp=m[keeper].stamp;j->victim_stamp=m[victim].stamp;j->action=action;
 if(!j->keep||!j->victim){djob_free(j);return NULL;}return dlaunch(j);
}
DupJob*dup_export_start(const DupResult*r,const char*path,int json){if(!r||!path||!*path)return NULL;DupJob*j=calloc(1,sizeof *j);if(!j)return NULL;j->action=DUP_EXPORT;j->json=json;j->export_result=r;j->victim=DUP(path);if(!j->victim){djob_free(j);return NULL;}return dlaunch(j);}
void dup_progress(DupJob*j,DupProgress*p){memset(p,0,sizeof *p);if(j){p->stage=da_get(&j->stage);p->done=da_get(&j->done);p->total=da_get(&j->total);p->scanned=da_get(&j->scanned);p->canceling=da_get(&j->cancel);}}
void dup_cancel(DupJob*j){if(j)da_set(&j->cancel,1);}
int dup_ready(DupJob*j){return j&&da_get(&j->ready);}
static void djoin(DupJob*j){
#ifdef _WIN32
 WaitForSingleObject(j->thread,INFINITE);CloseHandle(j->thread);
#else
 pthread_join(j->thread,NULL);
#endif
}
DupResult*dup_take(DupJob*j){if(!j)return NULL;djoin(j);DupResult*r=j->result;djob_free(j);return r;}
int dup_action_take(DupJob*j,char*msg,size_t n){if(!j)return 0;djoin(j);int ok=j->ok;snprintf(msg,n,"%s",*j->message?j->message:"Cleanup failed.");djob_free(j);return ok;}
static void dcsv(FILE*f,const char*s){fputc('"',f);/* Spreadsheet formula injection mitigation for paths. */if(*s&&strchr("=+-@\t\r",*s))fputc('\'',f);for(;*s;s++){if(*s=='"')fputc('"',f);fputc(*s,f);}fputc('"',f);}
static void djson(FILE*f,const char*s){fputc('"',f);for(const unsigned char*p=(const unsigned char*)s;*p;p++){if(*p=='"'||*p=='\\'){fputc('\\',f);fputc(*p,f);}else if(*p<32)fprintf(f,"\\u%04x",(unsigned)*p);else fputc(*p,f);}fputc('"',f);}
int dup_export(const DupResult*r,const char*path,int json,char*err,size_t n){
 if(!r||!r->groups||!path||!*path||dremote(path)||!safe_local_write_path(path)){snprintf(err,n,"No results or invalid local export path.");return 0;}
 /* Exclusive creation: never replace an existing file. */
 FILE*f=dfile(path,"wbx");if(!f){snprintf(err,n,"Cannot create export (existing file or permissions).");return 0;}
 if(json)fprintf(f,"{\"partial\":%s,\"logical_savings\":%" PRIu64 ",\"groups\":[",r->partial?"true":"false",r->savings);
 else fputs("group,kind,path,bytes,mtime_native,group_logical_savings,hardlink,remote,keeper,partial\n",f);
 for(int g=0;g<r->group_count;g++){const DupGroup*q=r->groups+g;if(json)fprintf(f,"%s{\"group\":%d,\"kind\":\"%s\",\"bytes\":%" PRIu64 ",\"logical_savings\":%" PRIu64 ",\"members\":[",g?",":"",g+1,q->kind==F_DIR?"directory":"file",q->size,q->savings);
  for(int j=0;j<q->count;j++){int i=r->members[q->first+j];Node*v=r->scan->nodes+i;unsigned flags=r->entries[i].flags;
   if(json){fprintf(f,"%s{\"path\":",j?",":"");djson(f,v->path);fprintf(f,",\"mtime_native\":%" PRIu64 ",\"hardlink\":%s,\"remote\":%s,\"keeper\":%s}",v->mtime,flags&DUP_HARDLINK?"true":"false",flags&DUP_REMOTE?"true":"false",flags&DUP_KEEPER?"true":"false");}
   else{fprintf(f,"%d,%s,",g+1,q->kind==F_DIR?"directory":"file");dcsv(f,v->path);fprintf(f,",%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%d,%d,%d,%d\n",q->size,v->mtime,q->savings,!!(flags&DUP_HARDLINK),!!(flags&DUP_REMOTE),!!(flags&DUP_KEEPER),r->partial);}
  }if(json)fputs("]}",f);
 }if(json)fputs("]}\n",f);int ok=!ferror(f);if(fclose(f))ok=0;snprintf(err,n,ok?"Duplicate report exported.":"Export failed; partial report may remain.");return ok;
}
