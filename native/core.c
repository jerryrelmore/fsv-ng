#ifndef _WIN32
#define _GNU_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include "core.h"
#include "walk.h"
#include "layouts.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <errno.h>
#include <limits.h>
#include <inttypes.h>
#include <ctype.h>
#include <sys/stat.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <shellapi.h>
#define DUP _strdup
#define CLOSE_SOCKET closesocket
#else
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <pthread.h>
#include <stdatomic.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <sys/time.h>
#include <netdb.h>
#include <signal.h>
#include <sys/syscall.h>
#define DUP strdup
#define CLOSE_SOCKET close
#endif
#include <libssh2.h>
#include <libssh2_sftp.h>
static int cp(char *d,size_t n,const char *s){size_t l=strlen(s);if(l>=n)return 0;memcpy(d,s,l+1);return 1;}
static int join(char *d,size_t n,const char *a,const char *b){size_t l=strlen(a);int sep=l&&a[l-1]=='/';
#ifdef _WIN32
if(l&&a[l-1]=='\\'&&strncmp(a,"sftp://",7))sep=1;
#endif
int k=snprintf(d,n,"%s%s%s",a,sep?"":"/",b);return k>=0&&(size_t)k<n;}
const char *home_path(void){
#ifdef _WIN32
const char *h=getenv("USERPROFILE");return h?h:"C:/";
#else
const char *h=getenv("HOME");return h?h:"/";
#endif
}
int init_core(void){
#ifdef _WIN32
WSADATA d;if(WSAStartup(MAKEWORD(2,2),&d))return 0;
#else
signal(SIGCHLD,SIG_IGN);
#endif
return libssh2_init(0)==0;}
void close_core(void){libssh2_exit();
#ifdef _WIN32
WSACleanup();
#endif
}
int parse_remote(const char *u,Remote *r){
memset(r,0,sizeof *r);r->port=22;if(strncmp(u,"sftp://",7))return 0;
const char *p=u+7,*s=strchr(p,'/'),*a=strchr(p,'@');if(!s||!a||a>=s||a==p||memchr(p,':',(size_t)(a-p))||a-p>=256)return 0;
memcpy(r->user,p,(size_t)(a-p));p=a+1;const char *e=s,*port=NULL;
if(p<s&&*p=='['){p++;e=memchr(p,']',(size_t)(s-p));if(!e)return 0;if(e+1<s){if(e[1]!=':')return 0;port=e+2;}}
else{const char *c=memchr(p,':',(size_t)(s-p));if(c){e=c;port=c+1;}}
if(e<=p||e-p>=256)return 0;memcpy(r->host,p,(size_t)(e-p));
if(port){unsigned v=0;if(port==s)return 0;for(;port<s;port++){if(!isdigit((unsigned char)*port))return 0;v=v*10+(*port-'0');if(v>65535)return 0;}if(!v)return 0;r->port=v;}
return cp(r->path,sizeof r->path,s);}
int parent_path(const char *p,char *o,size_t n){
if(!cp(o,n,p))return 0;size_t l=strlen(o),m=0;
if(!strncmp(o,"sftp://",7)){char *q=strchr(o+7,'/');if(!q)return 0;m=(size_t)(q-o)+1;}
else if(l>=3&&o[1]==':')m=3;else if(o[0]=='/')m=1;
while(l>m&&(o[l-1]=='/'||o[l-1]=='\\'))o[--l]=0;if(l<=m)return 0;
while(l>m&&o[l-1]!='/'&&o[l-1]!='\\')l--;if(!l)return cp(o,n,".");if(l>m)l--;o[l]=0;return 1;}
static void partial(Scan*s,int i){s->partial=1;if(i>=0)s->nodes[i].partial=1;}
static int add(Scan*s,int p,const char *name,const char *path,Kind k,uint64_t bytes,uint64_t t){
if(s->count==s->cap){
 if(!s->analysis||s->cap>INT_MAX/2){partial(s,p);return -1;}
 int cap=s->cap*2;Node *v=realloc(s->nodes,(size_t)cap*sizeof *v);if(!v){partial(s,p);return -1;}s->nodes=v;s->cap=cap;
}char *a=DUP(name),*b=DUP(path);if(!a||!b){free(a);free(b);partial(s,p);return -1;}
int i=s->count++;if(s->progress)s->progress(s->context,s->count);s->nodes[i]=(Node){a,b,bytes,t,p,-1,-1,-1,p<0?0:s->nodes[p].depth+1,0,k};
if(p>=0){Node*v=&s->nodes[p];if(v->last>=0)s->nodes[v->last].next=i;else v->first=i;v->last=i;}return i;}
void scan_free(Scan*s){if(s){for(int i=0;i<s->count;i++){free(s->nodes[i].name);free(s->nodes[i].path);}free(s->nodes);free(s);}}
int find_node(Scan*s,const char*p){if(s)for(int i=0;i<s->count;i++)if(!strcmp(s->nodes[i].path,p))return i;return -1;}
#ifdef _WIN32
static int wide(const char*p,wchar_t*w,int n){return MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,p,-1,w,n)>0;}
static int narrow(const wchar_t*w,char*p,int n){return WideCharToMultiByte(CP_UTF8,0,w,-1,p,n,NULL,NULL)>0;}
static Kind kind(DWORD a){return a&FILE_ATTRIBUTE_REPARSE_POINT?LINK:a&FILE_ATTRIBUTE_DIRECTORY?F_DIR:FILE_NODE;}
static void local(Scan*s){
wchar_t w[PATH_CAP];if(!wide(s->root,w,PATH_CAP))return;DWORD a=GetFileAttributesW(w);
if(a==INVALID_FILE_ATTRIBUTES||kind(a)!=F_DIR){snprintf(s->error,sizeof s->error,"Not a readable real directory");return;}
if(add(s,-1,s->root,s->root,F_DIR,0,0)<0)return;
for(int i=0;i<s->count;i++){if(s->stop&&s->stop(s->context)){s->partial=1;break;}Node*v=&s->nodes[i];if(v->kind!=F_DIR)continue;if(v->depth>=(s->analysis?512:64)||(!s->analysis&&s->count==s->cap)){partial(s,i);continue;}
char pat[PATH_CAP];if(!join(pat,sizeof pat,v->path,"*")||!wide(pat,w,PATH_CAP)){partial(s,i);continue;}
WIN32_FIND_DATAW d;HANDLE h=FindFirstFileW(w,&d);if(h==INVALID_HANDLE_VALUE){if(GetLastError()!=ERROR_FILE_NOT_FOUND)partial(s,i);continue;}
do{if(s->stop&&s->stop(s->context)){partial(s,i);break;}char name[1024],p[PATH_CAP];if(!narrow(d.cFileName,name,sizeof name)){partial(s,i);continue;}if(!strcmp(name,".")||!strcmp(name,".."))continue;
if(!join(p,sizeof p,s->nodes[i].path,name)){partial(s,i);continue;}Kind k=kind(d.dwFileAttributes);
uint64_t bytes=((uint64_t)d.nFileSizeHigh<<32)|d.nFileSizeLow,t=((uint64_t)d.ftLastWriteTime.dwHighDateTime<<32)|d.ftLastWriteTime.dwLowDateTime;
if(add(s,i,name,p,k,k==FILE_NODE?bytes:0,t)<0)break;
}while(FindNextFileW(h,&d));if(GetLastError()!=ERROR_NO_MORE_FILES&&s->count<s->cap)partial(s,i);FindClose(h);}
}
#else
static Kind kind(mode_t m){return S_ISLNK(m)?LINK:S_ISDIR(m)?F_DIR:S_ISREG(m)?FILE_NODE:OTHER;}
static void local(Scan*s){
struct stat root;if(lstat(s->root,&root)||!S_ISDIR(root.st_mode)){snprintf(s->error,sizeof s->error,"Not a readable real directory");return;}
if(add(s,-1,s->root,s->root,F_DIR,0,0)<0)return;
for(int i=0;i<s->count;i++){if(s->stop&&s->stop(s->context)){s->partial=1;break;}Node*v=&s->nodes[i];if(v->kind!=F_DIR)continue;if(v->depth>=(s->analysis?512:64)||(!s->analysis&&s->count==s->cap)){partial(s,i);continue;}
int fd=open(v->path,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);if(fd<0){partial(s,i);continue;}DIR *d=fdopendir(fd);if(!d){close(fd);partial(s,i);continue;}
for(;;){if(s->stop&&s->stop(s->context)){partial(s,i);break;}errno=0;struct dirent *e=readdir(d);if(!e){if(errno)partial(s,i);break;}if(!strcmp(e->d_name,".")||!strcmp(e->d_name,".."))continue;
char p[PATH_CAP];struct stat st;if(!join(p,sizeof p,s->nodes[i].path,e->d_name)||fstatat(fd,e->d_name,&st,AT_SYMLINK_NOFOLLOW)){partial(s,i);continue;}Kind k=kind(st.st_mode);
if(st.st_dev!=root.st_dev){partial(s,i);continue;}if(add(s,i,e->d_name,p,k,k==FILE_NODE||k==LINK?(uint64_t)st.st_size:0,(uint64_t)st.st_mtime)<0)break;}
closedir(d);}
}
#endif
typedef struct {libssh2_socket_t sock;int connected;LIBSSH2_SESSION *s;LIBSSH2_SFTP *f;} Conn;
static void disconnect(Conn*c){if(c->f)libssh2_sftp_shutdown(c->f);if(c->s){libssh2_session_disconnect(c->s,"FSV-NG");libssh2_session_free(c->s);}if(c->connected)CLOSE_SOCKET(c->sock);}
static int tcp(Remote*r,Conn*c){
struct addrinfo hint={0},*list=NULL;hint.ai_family=AF_UNSPEC;hint.ai_socktype=SOCK_STREAM;char port[16];snprintf(port,sizeof port,"%u",r->port);if(getaddrinfo(r->host,port,&hint,&list))return 0;
for(struct addrinfo*a=list;a;a=a->ai_next){libssh2_socket_t fd=socket(a->ai_family,a->ai_socktype,a->ai_protocol);
#ifdef _WIN32
if(fd==INVALID_SOCKET)continue;u_long mode=1;ioctlsocket(fd,FIONBIO,&mode);
#else
if(fd<0)continue;if(fd>=FD_SETSIZE){close(fd);continue;}int flags=fcntl(fd,F_GETFL,0);fcntl(fd,F_SETFL,flags|O_NONBLOCK);
#endif
int rc=connect(fd,a->ai_addr,(int)a->ai_addrlen);if(rc){fd_set f;FD_ZERO(&f);FD_SET(fd,&f);struct timeval tv={5,0};rc=select((int)fd+1,NULL,&f,NULL,&tv);int e=1;
#ifdef _WIN32
int len=sizeof e;
#else
socklen_t len=sizeof e;
#endif
rc=rc>0&&!getsockopt(fd,SOL_SOCKET,SO_ERROR,(char*)&e,&len)&&!e?0:-1;}
if(!rc){
#ifdef _WIN32
mode=0;ioctlsocket(fd,FIONBIO,&mode);DWORD t=8000;setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,(char*)&t,sizeof t);setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,(char*)&t,sizeof t);
#else
fcntl(fd,F_SETFL,flags);struct timeval t={8,0};setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&t,sizeof t);setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&t,sizeof t);
#endif
c->sock=fd;c->connected=1;break;}CLOSE_SOCKET(fd);}
freeaddrinfo(list);return c->connected;}
static int ssh(Remote*r,Conn*c,char*err,size_t en){
memset(c,0,sizeof *c);const char *why="TCP connection failed";if(!tcp(r,c))goto fail;
c->s=libssh2_session_init();if(!c->s)goto fail;libssh2_session_set_timeout(c->s,8000);
why="SSH handshake failed";if(libssh2_session_handshake(c->s,c->sock))goto fail;
why="Unknown or changed SSH host key; verify using OpenSSH first.";
LIBSSH2_KNOWNHOSTS*k=libssh2_knownhost_init(c->s);if(!k)goto fail;char p[PATH_CAP];size_t len=0;int type=0;const char*key=libssh2_session_hostkey(c->s,&len,&type);
if(join(p,sizeof p,home_path(),".ssh/known_hosts"))libssh2_knownhost_readfile(k,p,LIBSSH2_KNOWNHOST_FILE_OPENSSH);
struct libssh2_knownhost *match=NULL;int result=key?libssh2_knownhost_checkp(k,r->host,(int)r->port,key,len,LIBSSH2_KNOWNHOST_TYPE_PLAIN|LIBSSH2_KNOWNHOST_KEYENC_RAW,&match):-1;libssh2_knownhost_free(k);
if(result!=LIBSSH2_KNOWNHOST_CHECK_MATCH)goto fail;
why="SSH key authentication failed; use your SSH agent or default key.";
int ok=0;LIBSSH2_AGENT*a=libssh2_agent_init(c->s);if(a){if(!libssh2_agent_connect(a)&&!libssh2_agent_list_identities(a)){struct libssh2_agent_publickey *id=NULL,*prev=NULL;while(!libssh2_agent_get_identity(a,&id,prev)){if(!libssh2_agent_userauth(a,r->user,id)){ok=1;break;}prev=id;}}libssh2_agent_disconnect(a);libssh2_agent_free(a);}
const char*keys[]={".ssh/id_ed25519",".ssh/id_rsa",".ssh/id_ecdsa",NULL};for(int i=0;!ok&&keys[i];i++)if(join(p,sizeof p,home_path(),keys[i]))ok=!libssh2_userauth_publickey_fromfile(c->s,r->user,NULL,p,NULL);
if(!ok)goto fail;why="SFTP initialization failed";c->f=libssh2_sftp_init(c->s);if(!c->f)goto fail;return 1;
fail:snprintf(err,en,"%s",why);disconnect(c);return 0;}
static Kind remote_kind(unsigned long m){return LIBSSH2_SFTP_S_ISLNK(m)?LINK:LIBSSH2_SFTP_S_ISDIR(m)?F_DIR:LIBSSH2_SFTP_S_ISREG(m)?FILE_NODE:OTHER;}
static void remote(Scan*s,Remote*r){
Conn c;if(!ssh(r,&c,s->error,sizeof s->error))return;LIBSSH2_SFTP_ATTRIBUTES a={0};
if(libssh2_sftp_lstat(c.f,r->path,&a)||!(a.flags&LIBSSH2_SFTP_ATTR_PERMISSIONS)||remote_kind(a.permissions)!=F_DIR){snprintf(s->error,sizeof s->error,"Remote root is not a real directory");goto end;}
if(add(s,-1,s->root,s->root,F_DIR,0,0)<0)goto end;
for(int i=0;i<s->count;i++){if(s->stop&&s->stop(s->context)){s->partial=1;break;}Node*v=&s->nodes[i];if(v->kind!=F_DIR)continue;if(v->depth>=(s->analysis?512:64)||(!s->analysis&&s->count==s->cap)){partial(s,i);continue;}
Remote loc;if(!parse_remote(v->path,&loc)){partial(s,i);continue;}LIBSSH2_SFTP_ATTRIBUTES current={0};if(libssh2_sftp_lstat(c.f,loc.path,&current)||!(current.flags&LIBSSH2_SFTP_ATTR_PERMISSIONS)||remote_kind(current.permissions)!=F_DIR){partial(s,i);continue;}LIBSSH2_SFTP_HANDLE*h=libssh2_sftp_opendir(c.f,loc.path);if(!h){partial(s,i);continue;}
char name[1024],p[PATH_CAP];for(;;){if(s->stop&&s->stop(s->context)){partial(s,i);break;}memset(&a,0,sizeof a);int n=libssh2_sftp_readdir(h,name,sizeof name-1,&a);if(n<=0){if(n<0)partial(s,i);break;}name[n]=0;if(!strcmp(name,".")||!strcmp(name,".."))continue;
if(strchr(name,'/')||!(a.flags&LIBSSH2_SFTP_ATTR_PERMISSIONS)||!join(p,sizeof p,s->nodes[i].path,name)){partial(s,i);continue;}Kind k=remote_kind(a.permissions);
if(add(s,i,name,p,k,k==FILE_NODE||k==LINK?(uint64_t)a.filesize:0,(uint64_t)a.mtime)<0)break;}libssh2_sftp_closedir(h);}
end:disconnect(&c);}
Scan *scan_path(const char*p,int cap){Scan*s=calloc(1,sizeof *s);if(!s)return NULL;s->cap=cap<1?1:cap>SCAN_CAP?SCAN_CAP:cap;s->nodes=calloc(s->cap,sizeof(Node));if(!s->nodes){free(s);return NULL;}
if(!cp(s->root,sizeof s->root,p)){snprintf(s->error,sizeof s->error,"Path too long");return s;}
if(!strncmp(p,"sftp://",7)){Remote r;if(parse_remote(p,&r))remote(s,&r);else snprintf(s->error,sizeof s->error,"Use sftp://user@host[:port]/path");}else local(s);
for(int i=s->count-1;i>0;i--){Node*v=&s->nodes[i],*q=&s->nodes[v->parent];q->size=UINT64_MAX-q->size<v->size?UINT64_MAX:q->size+v->size;if(v->partial)q->partial=1;}return s;}
float height(uint64_t b,Kind k,int u){if(u)return .42f;float l=log10f(1.f+(float)b);return k==F_DIR?fminf(.7f,.28f+.030f*l):.25f+1.06f*l;}
static void put(Block*b,int*n,int max,int i,float x,float y,float z,float w,float h,float d){if(*n<max)b[(*n)++]=(Block){x,y+h/2,z,w,h,d,i};}
static void map(Scan*,Block*,int*,int,int,float,float,float,float,float,int,int);
static void split(Scan*s,Block*b,int*n,int max,int*ids,int count,float x,float y,float z,float w,float d,int dep,int u){
if(!count||*n>=max)return;
if(count==1){int i=*ids;Node*v=&s->nodes[i];float h=height(v->size,v->kind,u),pad=WALK_GUTTER;w=fmaxf(w*.72f,w-pad);d=fmaxf(d*.72f,d-pad);
put(b,n,max,i,x,y,z,w,h,d);if(v->kind==F_DIR&&dep>1)map(s,b,n,max,i,x,y+h,z,w*.86f,d*.86f,dep-1,u);return;}
double sum=0,part=0;for(int i=0;i<count;i++)sum+=1+sqrt((double)s->nodes[ids[i]].size);int k=0;while(k<count-1&&part<sum/2)part+=1+sqrt((double)s->nodes[ids[k++]].size);
float r=fmaxf(.07f,fminf(.93f,(float)(part/sum)));
if(w>=d){float a=w*r;split(s,b,n,max,ids,k,x-w/2+a/2,y,z,a,d,dep,u);split(s,b,n,max,ids+k,count-k,x-w/2+a+(w-a)/2,y,z,w-a,d,dep,u);}
else{float a=d*r;split(s,b,n,max,ids,k,x,y,z-d/2+a/2,w,a,dep,u);split(s,b,n,max,ids+k,count-k,x,y,z-d/2+a+(d-a)/2,w,d-a,dep,u);}}
static void map(Scan*s,Block*b,int*n,int max,int i,float x,float y,float z,float w,float d,int dep,int u){int ids[512],k=0;for(int j=s->nodes[i].first;j>=0&&k<512;j=s->nodes[j].next)ids[k++]=j;split(s,b,n,max,ids,k,x,y,z,w,d,dep,u);}
static void tree(Scan*s,Block*b,int*n,int max,int i,float*c,int lev,int dep,int u){
if(*n>=max)return;int f=0;for(int j=s->nodes[i].first;j>=0&&f<256;j=s->nodes[j].next)if(s->nodes[j].kind!=F_DIR)f++;
int side=(int)ceil(sqrt(f?f:1));float w=fmaxf(5,side*2.3f+2),x=*c+w/2,z=lev*42.f,h=height(s->nodes[i].size,F_DIR,u);*c+=w+4;put(b,n,max,i,x,0,z,w,h,w);if(dep<1)return;
f=0;for(int j=s->nodes[i].first;j>=0&&f<256&&*n<max;j=s->nodes[j].next)if(s->nodes[j].kind!=F_DIR){put(b,n,max,j,x-w/2+2+(f%side)*2.3f,h,z-w/2+2+(f/side)*2.3f,1.6f,height(s->nodes[j].size,s->nodes[j].kind,u),1.6f);f++;}
if(dep>1)for(int j=s->nodes[i].first;j>=0&&*n<max;j=s->nodes[j].next)if(s->nodes[j].kind==F_DIR)tree(s,b,n,max,j,c,lev+1,dep-1,u);}
int make_layout(Scan*s,Block*b,int max,int dep,int tr,int u){if(!s||!s->count||max<=0)return 0;int n=0;if(tr==LAYOUT_RADIAL)return radial_layout(s,b,max,dep,u);if(tr==LAYOUT_TOPOLOGY)return topology_layout(s,b,max,u);if(tr==LAYOUT_TREE){float c=0;tree(s,b,&n,max,0,&c,0,dep,u);}else{int children=0;for(int i=s->nodes[0].first;i>=0;i=s->nodes[i].next)children++;float w=fminf(140,fmaxf(28,sqrtf((float)children)*5.f)),h=height(s->nodes[0].size,F_DIR,u);put(b,&n,max,0,0,0,0,w,h,w);map(s,b,&n,max,0,0,h,0,w*.94f,w*.94f,dep,u);}return n;}
void size_text(uint64_t b,char*out,size_t n){const char*u[]={"B","KiB","MiB","GiB","TiB","PiB","EiB"};double v=(double)b;int i=0;while(v>=1024&&i<6){v/=1024;i++;}snprintf(out,n,i?"%.1f %s":"%.0f %s",v,u[i]);}
static int read_data(const char*p,char*out,size_t n,size_t *length,char*err,size_t en){
if(n<1)return 0;size_t got=0;if(!strncmp(p,"sftp://",7)){
Remote r;Conn c;if(!parse_remote(p,&r)){snprintf(err,en,"Invalid SFTP path");return 0;}if(!ssh(&r,&c,err,en))return 0;
LIBSSH2_SFTP_ATTRIBUTES a={0};if(libssh2_sftp_lstat(c.f,r.path,&a)||!(a.flags&LIBSSH2_SFTP_ATTR_PERMISSIONS)||remote_kind(a.permissions)!=FILE_NODE){snprintf(err,en,"Not a regular remote file");disconnect(&c);return 0;}
LIBSSH2_SFTP_HANDLE*h=libssh2_sftp_open(c.f,r.path,LIBSSH2_FXF_READ,0);if(!h){snprintf(err,en,"Cannot open remote file");disconnect(&c);return 0;}
while(got<n){int k=(int)libssh2_sftp_read(h,out+got,n-got);if(k<0){snprintf(err,en,"Remote read failed");libssh2_sftp_close(h);disconnect(&c);return 0;}if(!k)break;got+=(size_t)k;}
libssh2_sftp_close(h);disconnect(&c);
}else{
#ifdef _WIN32
wchar_t w[PATH_CAP];if(!wide(p,w,PATH_CAP))return 0;HANDLE h=CreateFileW(w,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,NULL);
if(h==INVALID_HANDLE_VALUE){snprintf(err,en,"Cannot open file");return 0;}BY_HANDLE_FILE_INFORMATION a;DWORD k=0;
if(GetFileType(h)!=FILE_TYPE_DISK||!GetFileInformationByHandle(h,&a)||(a.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))||!ReadFile(h,out,(DWORD)n,&k,NULL)){CloseHandle(h);snprintf(err,en,"Not a regular readable file");return 0;}got=k;CloseHandle(h);
#else
int fd=open(p,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);struct stat a;if(fd<0||fstat(fd,&a)||!S_ISREG(a.st_mode)){if(fd>=0)close(fd);snprintf(err,en,"Not a regular readable file");return 0;}while(got<n){ssize_t k=read(fd,out+got,n-got);if(k<0&&errno==EINTR)continue;if(k<0){close(fd);snprintf(err,en,"Read failed");return 0;}if(!k)break;got+=(size_t)k;}close(fd);
#endif
}
*length=got;return 1;}
int read_text(const char*p,char*out,size_t n,char*err,size_t en){size_t got=0;if(n<2||!read_data(p,out,n-1,&got,err,en))return 0;
for(size_t i=0;i<got;i++){unsigned char c=(unsigned char)out[i];if(!c||(c<32&&c!='\n'&&c!='\r'&&c!='\t')){snprintf(err,en,"Binary file: open with the default application");return 0;}}out[got]=0;return 1;}
int open_local(const char*p){if(!strncmp(p,"sftp://",7))return 0;
#ifdef _WIN32
wchar_t w[PATH_CAP];if(!wide(p,w,PATH_CAP))return 0;DWORD a=GetFileAttributesW(w);if(a==INVALID_FILE_ATTRIBUTES||kind(a)!=FILE_NODE)return 0;return (INT_PTR)ShellExecuteW(NULL,L"open",w,NULL,NULL,SW_SHOWNORMAL)>32;
#else
struct stat st;if(lstat(p,&st)||!S_ISREG(st.st_mode))return 0;pid_t pid=fork();if(pid==0){execlp("xdg-open","xdg-open",p,(char*)NULL);_exit(127);}return pid>0;
#endif
}
/* Resolve only local regular files and directories. Remote paths remain in-app
 * because a native file manager may not share FSV's SSH connection. */
int explorer_path(const Scan*s,int id,char*out,size_t cap){
 if(!s||id<0||id>=s->count)return 0;const Node*v=&s->nodes[id];
 if(!v->path||!strncmp(v->path,"sftp://",7))return 0;
 if(v->kind==F_DIR)return cp(out,cap,v->path);
 if(v->kind==FILE_NODE){
#ifdef _WIN32
 return parent_path(v->path,out,cap);
#else
 const char *slash=strrchr(v->path,'/');if(!slash)return cp(out,cap,".");
 size_t len=slash==v->path?1:(size_t)(slash-v->path);if(len>=cap)return 0;memcpy(out,v->path,len);out[len]=0;return 1;
#endif
 }
 return 0;
}
int open_directory(const char*p){
 if(!p||!*p||!strncmp(p,"sftp://",7))return 0;
#ifdef _WIN32
 wchar_t w[PATH_CAP],full[PATH_CAP];if(!wide(p,w,PATH_CAP))return 0;
 DWORD n=GetFullPathNameW(w,PATH_CAP,full,NULL);if(!n||n>=PATH_CAP)return 0;
 DWORD attrs=GetFileAttributesW(full);if(attrs==INVALID_FILE_ATTRIBUTES||!(attrs&FILE_ATTRIBUTE_DIRECTORY))return 0;
 return (INT_PTR)ShellExecuteW(NULL,L"open",full,NULL,NULL,SW_SHOWNORMAL)>32;
#else
 char *full=realpath(p,NULL);if(!full)return 0;struct stat st;if(stat(full,&st)||!S_ISDIR(st.st_mode)){free(full);return 0;}
 pid_t pid=fork();if(pid==0){execlp("xdg-open","xdg-open",full,(char*)NULL);_exit(127);}free(full);return pid>0;
#endif
}
/* The application never overwrites an existing destination. Directory removal
 * is deliberately non-recursive. All remote operations use SFTP only. */
typedef struct {int remote;Conn conn;Remote r;LIBSSH2_SFTP_HANDLE *h;
#ifdef _WIN32
HANDLE local;
#else
int local;
#endif
} Stream;
static int stream_open(Stream*t,const char*p,int writing,char*err,size_t en){
memset(t,0,sizeof *t);t->remote=!strncmp(p,"sftp://",7);
if(t->remote){if(!parse_remote(p,&t->r)){snprintf(err,en,"Invalid SFTP path");return 0;}if(!ssh(&t->r,&t->conn,err,en))return 0;
LIBSSH2_SFTP_ATTRIBUTES a={0};if(!writing&&(libssh2_sftp_lstat(t->conn.f,t->r.path,&a)||!(a.flags&LIBSSH2_SFTP_ATTR_PERMISSIONS)||remote_kind(a.permissions)!=FILE_NODE)){snprintf(err,en,"Source is not a regular remote file");disconnect(&t->conn);return 0;}
t->h=libssh2_sftp_open(t->conn.f,t->r.path,writing?LIBSSH2_FXF_WRITE|LIBSSH2_FXF_CREAT|LIBSSH2_FXF_EXCL:LIBSSH2_FXF_READ,0600);
if(!t->h){snprintf(err,en,writing?"Cannot create remote destination exclusively":"Cannot read remote source");disconnect(&t->conn);return 0;}return 1;}
#ifdef _WIN32
wchar_t w[PATH_CAP];if(!wide(p,w,PATH_CAP)){snprintf(err,en,"Invalid local path");return 0;}
t->local=CreateFileW(w,writing?GENERIC_WRITE:GENERIC_READ,writing?0:FILE_SHARE_READ,NULL,writing?CREATE_NEW:OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,NULL);
if(t->local!=INVALID_HANDLE_VALUE){BY_HANDLE_FILE_INFORMATION a;if(GetFileType(t->local)==FILE_TYPE_DISK&&GetFileInformationByHandle(t->local,&a)&&!(a.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)))return 1;CloseHandle(t->local);}
#else
t->local=open(p,writing?O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC:O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC,0600);
if(t->local>=0){struct stat st;if(!fstat(t->local,&st)&&S_ISREG(st.st_mode))return 1;close(t->local);}
#endif
snprintf(err,en,writing?"Cannot create local destination exclusively":"Cannot read regular local file");return 0;}
static int stream_read(Stream*t,char*b,int n){
if(t->remote)return (int)libssh2_sftp_read(t->h,b,(size_t)n);
#ifdef _WIN32
DWORD got=0;return ReadFile(t->local,b,(DWORD)n,&got,NULL)?(int)got:-1;
#else
ssize_t k;do{k=read(t->local,b,(size_t)n);}while(k<0&&errno==EINTR);return (int)k;
#endif
}
static int stream_write(Stream*t,const char*b,int n){while(n){int k;
if(t->remote)k=(int)libssh2_sftp_write(t->h,b,(size_t)n);
else{
#ifdef _WIN32
DWORD got=0;k=WriteFile(t->local,b,(DWORD)n,&got,NULL)?(int)got:-1;
#else
ssize_t x;do{x=write(t->local,b,(size_t)n);}while(x<0&&errno==EINTR);k=(int)x;
#endif
}if(k<=0)return 0;b+=k;n-=k;}return 1;}
static int stream_close(Stream*t){if(t->remote){int ok=libssh2_sftp_close(t->h)==0;disconnect(&t->conn);return ok;}
#ifdef _WIN32
return CloseHandle(t->local)!=0;
#else
return close(t->local)==0;
#endif
}
static int same_remote(const Remote*a,const Remote*b){return a->port==b->port&&!strcmp(a->host,b->host)&&!strcmp(a->user,b->user);}
static int valid_leaf(const char*p){if(!strncmp(p,"\\\\.\\",4)||!strncmp(p,"//./",4))return 0;size_t n=strlen(p);if(!n||p[n-1]=='/'||p[n-1]=='\\')return 0;const char*q=strrchr(p,'/'),*r=strrchr(p,'\\');if(!q||(r&&r>q))q=r;q=q?q+1:p;return strcmp(q,".")&&strcmp(q,"..");}
static int safe_local_write_path(const char*p){
if(!p||!strncmp(p,"sftp://",7))return 1;
#ifdef _WIN32
if(!strncmp(p,"\\\\?\\",4)||!strncmp(p,"\\\\.\\",4)||!strncmp(p,"//?/",4)||!strncmp(p,"//./",4))return 0;
for(int i=0;p[i];i++)if(p[i]==':'&&!(i==1&&isalpha((unsigned char)p[0])))return 0;
#endif
return 1;}
int file_operation(FileOp op,const char*src,const char*dst,Kind expected,char*err,size_t en){
if(op<OP_COPY||op>OP_DELETE||!src||!*src||!valid_leaf(src)||((op==OP_COPY||op==OP_RENAME)&&(!dst||!*dst||!valid_leaf(dst)||!strcmp(src,dst)))){snprintf(err,en,"Invalid source or destination path");return 0;}
if(!safe_local_write_path(src)||!safe_local_write_path(dst)){snprintf(err,en,"Device paths and NTFS alternate streams are not supported");return 0;}
if(op==OP_COPY||op==OP_CREATE){Stream in,out;int copy=op==OP_COPY;if(copy&&!stream_open(&in,src,0,err,en))return 0;if(!stream_open(&out,copy?dst:src,1,err,en)){if(copy)stream_close(&in);return 0;}int ok=1;if(copy){char buf[65536];for(;;){int k=stream_read(&in,buf,sizeof buf);if(k<0){ok=0;break;}if(!k)break;if(!stream_write(&out,buf,k)){ok=0;break;}}stream_close(&in);}if(!stream_close(&out))ok=0;snprintf(err,en,ok?"File operation complete":"Transfer failed; an incomplete destination may remain");return ok;}
int remote_path=!strncmp(src,"sftp://",7);
if(remote_path){Remote r,d;Conn c;if(!parse_remote(src,&r)||(op==OP_RENAME&&(!parse_remote(dst,&d)||!same_remote(&r,&d)))){snprintf(err,en,"Rename requires paths on the same SSH account");return 0;}if(!ssh(&r,&c,err,en))return 0;int ok=0;LIBSSH2_SFTP_ATTRIBUTES a={0};
if(op==OP_MKDIR)ok=libssh2_sftp_mkdir(c.f,r.path,0700)==0;
else if(!libssh2_sftp_lstat(c.f,r.path,&a)&&(a.flags&LIBSSH2_SFTP_ATTR_PERMISSIONS)&&remote_kind(a.permissions)==expected&&(expected==FILE_NODE||expected==F_DIR)){
if(op==OP_DELETE)ok=(expected==F_DIR?libssh2_sftp_rmdir(c.f,r.path):libssh2_sftp_unlink(c.f,r.path))==0;
if(op==OP_RENAME){LIBSSH2_SFTP_ATTRIBUTES b={0};int absent=libssh2_sftp_lstat(c.f,d.path,&b)!=0&&libssh2_sftp_last_error(c.f)==LIBSSH2_FX_NO_SUCH_FILE;if(absent)ok=libssh2_sftp_rename_ex(c.f,r.path,(unsigned)strlen(r.path),d.path,(unsigned)strlen(d.path),0)==0;}}
disconnect(&c);snprintf(err,en,ok?"SFTP operation complete":"SFTP operation refused or failed (permissions, existing destination, or nonempty folder)");return ok;}
if(op==OP_RENAME&&!strncmp(dst,"sftp://",7)){snprintf(err,en,"Use Copy for transfers between devices");return 0;}
int ok=0;
#ifdef _WIN32
wchar_t a[PATH_CAP],b[PATH_CAP];if(!wide(src,a,PATH_CAP))return 0;
if(op==OP_MKDIR)ok=CreateDirectoryW(a,NULL)!=0;
else {DWORD attrs=GetFileAttributesW(a);if(attrs!=INVALID_FILE_ATTRIBUTES&&kind(attrs)==expected&&(expected==FILE_NODE||expected==F_DIR)){
if(op==OP_DELETE)ok=(expected==F_DIR?RemoveDirectoryW(a):DeleteFileW(a))!=0;
if(op==OP_RENAME&&wide(dst,b,PATH_CAP))ok=MoveFileExW(a,b,0)!=0;}}
#else
struct stat st;if(op==OP_MKDIR)ok=mkdir(src,0700)==0;
else if(!lstat(src,&st)&&kind(st.st_mode)==expected&&(expected==FILE_NODE||expected==F_DIR)){
if(op==OP_DELETE)ok=(expected==F_DIR?rmdir(src):unlink(src))==0;
#ifdef SYS_renameat2
if(op==OP_RENAME)ok=syscall(SYS_renameat2,AT_FDCWD,src,AT_FDCWD,dst,1)==0;
#endif
}
#endif
snprintf(err,en,ok?"Local operation complete":"Operation refused or failed (permissions, existing destination, or nonempty folder)");return ok;
}
#include "duplicates_impl.h"
struct Job{char path[PATH_CAP],dest[PATH_CAP];FileOp op;Kind kind;int cap;Scan*result;int preview,ok;unsigned char *image;int image_len;char text[16384],error[256];
#ifdef _WIN32
HANDLE thread;
#else
pthread_t thread;atomic_int done;
#endif
};
static void work(Job*j){
if(j->preview==4){j->ok=file_operation(j->op,j->path,j->dest,j->kind,j->error,sizeof j->error);return;}
if(j->preview==2||j->preview==3){size_t got=0,cap=(j->preview==2?16:64)*1024*1024+1;j->image=malloc(cap);if(!j->image){snprintf(j->error,sizeof j->error,"Out of memory");return;}
j->ok=read_data(j->path,(char*)j->image,cap,&got,j->error,sizeof j->error);
if(got>=cap){j->ok=0;snprintf(j->error,sizeof j->error,"Media exceeds bounded preview limit");}
if(!j->ok){free(j->image);j->image=NULL;}else j->image_len=(int)got;
}else if(j->preview)j->ok=read_text(j->path,j->text,sizeof j->text,j->error,sizeof j->error);else j->result=scan_path(j->path,j->cap);}
#ifdef _WIN32
static DWORD WINAPI worker(LPVOID a){Job*j=a;work(j);return 0;}
#else
static void*worker(void*a){Job*j=a;work(j);atomic_store(&j->done,1);return NULL;}
#endif
static Job*start_job_full(const char*p,int cap,int preview,FileOp op,const char*dst,Kind k){Job*j=calloc(1,sizeof *j);if(!j)return NULL;if(!cp(j->path,sizeof j->path,p)){free(j);return NULL;}j->cap=cap;j->preview=preview;j->op=op;j->kind=k;if(dst&&!cp(j->dest,sizeof j->dest,dst)){free(j);return NULL;}
#ifdef _WIN32
j->thread=CreateThread(NULL,0,worker,j,0,NULL);if(!j->thread){free(j);return NULL;}
#else
atomic_init(&j->done,0);if(pthread_create(&j->thread,NULL,worker,j)){free(j);return NULL;}
#endif
return j;}
static Job*start_job(const char*p,int cap,int preview){return start_job_full(p,cap,preview,0,NULL,OTHER);}
Job*job_start(const char*p,int cap){return start_job(p,cap,0);}
Job*preview_start(const char*p){return start_job(p,0,1);}
Job*image_start(const char*p){return start_job(p,0,2);}
int job_ready(Job*j){if(!j)return 0;
#ifdef _WIN32
return WaitForSingleObject(j->thread,0)==WAIT_OBJECT_0;
#else
return atomic_load(&j->done);
#endif
}
Scan*job_take(Job*j){if(!j)return NULL;
#ifdef _WIN32
WaitForSingleObject(j->thread,INFINITE);CloseHandle(j->thread);
#else
pthread_join(j->thread,NULL);
#endif
Scan*s=j->result;free(j);return s;}

int preview_take(Job*j,char*out,size_t n){if(!j)return 0;
#ifdef _WIN32
WaitForSingleObject(j->thread,INFINITE);CloseHandle(j->thread);
#else
pthread_join(j->thread,NULL);
#endif
int ok=j->ok;snprintf(out,n,"%s",ok?j->text:*j->error?j->error:"Preview failed");free(j);return ok;}

unsigned char *image_take(Job*j,int*n,char*err,size_t en){if(!j)return NULL;
#ifdef _WIN32
WaitForSingleObject(j->thread,INFINITE);CloseHandle(j->thread);
#else
pthread_join(j->thread,NULL);
#endif
unsigned char *p=j->image;*n=j->image_len;if(!p)snprintf(err,en,"%s",*j->error?j->error:"Image read failed");free(j);return p;}

Job *media_start(const char*p){return start_job(p,0,3);}
unsigned char *media_take(Job*j,int*n,char*err,size_t en){return image_take(j,n,err,en);}
Job *fileop_start(FileOp op,const char*s,const char*d,Kind k){return start_job_full(s,0,4,op,d,k);}
int fileop_take(Job*j,char*out,size_t n){if(!j)return 0;
#ifdef _WIN32
WaitForSingleObject(j->thread,INFINITE);CloseHandle(j->thread);
#else
pthread_join(j->thread,NULL);
#endif
int ok=j->ok;snprintf(out,n,"%s",*j->error?j->error:"Operation failed");free(j);return ok;}

static int profile_file(char *path,size_t n){return join(path,n,home_path(),".fsv-ng-locations");}
int profiles_load(char paths[PROFILE_CAP][PATH_CAP]){
char path[PATH_CAP],err[128];if(!profile_file(path,sizeof path))return 0;
size_t cap=(PATH_CAP+1)*PROFILE_CAP+1,got=0;char *data=malloc(cap);if(!data)return 0;int count=0;
if(read_data(path,data,cap-1,&got,err,sizeof err)){data[got]=0;char *p=data;
while(*p&&count<PROFILE_CAP){char *end=strchr(p,'\n');if(end)*end=0;Remote r;if(*p&&parse_remote(p,&r)&&strlen(p)<PATH_CAP&&!strchr(p,'\r')){int duplicate=0;for(int i=0;i<count;i++)if(!strcmp(paths[i],p))duplicate=1;if(!duplicate)cp(paths[count++],PATH_CAP,p);}if(!end)break;p=end+1;}}
free(data);return count;}
int profile_save(const char*p,char*err,size_t en){Remote r;if(!parse_remote(p,&r)||strchr(p,'\r')||strchr(p,'\n')||strlen(p)>=PATH_CAP){snprintf(err,en,"Only valid SFTP addresses can be saved");return 0;}
char (*paths)[PATH_CAP]=calloc(PROFILE_CAP,PATH_CAP);if(!paths){snprintf(err,en,"Out of memory");return 0;}int n=profiles_load(paths);for(int i=0;i<n;i++)if(!strcmp(paths[i],p)){free(paths);snprintf(err,en,"Location already saved");return 1;}free(paths);if(n>=PROFILE_CAP){snprintf(err,en,"Eight saved locations maximum; edit ~/.fsv-ng-locations to remove one");return 0;}
char path[PATH_CAP];if(!profile_file(path,sizeof path))return 0;
char line[PATH_CAP+2];int len=snprintf(line,sizeof line,"%s\n",p);int ok=0;
#ifdef _WIN32
wchar_t w[PATH_CAP];if(!wide(path,w,PATH_CAP))return 0;HANDLE h=CreateFileW(w,FILE_APPEND_DATA,0,NULL,OPEN_ALWAYS,FILE_FLAG_OPEN_REPARSE_POINT,NULL);
if(h!=INVALID_HANDLE_VALUE){BY_HANDLE_FILE_INFORMATION a;DWORD done=0;if(GetFileType(h)==FILE_TYPE_DISK&&GetFileInformationByHandle(h,&a)&&!(a.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))&&!a.nFileSizeHigh&&a.nFileSizeLow<(PATH_CAP+1)*PROFILE_CAP)ok=WriteFile(h,line,(DWORD)len,&done,NULL)&&done==(DWORD)len;CloseHandle(h);}
#else
int fd=open(path,O_WRONLY|O_CREAT|O_APPEND|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC,0600);if(fd>=0){struct stat a;if(!fstat(fd,&a)&&S_ISREG(a.st_mode)&&a.st_size<(PATH_CAP+1)*PROFILE_CAP)ok=write(fd,line,(size_t)len)==len;close(fd);}
#endif
snprintf(err,en,ok?"LAN location saved":"Could not save LAN location");return ok;}

/* Theme is a single ASCII digit in a user-owned, non-followed regular file. */
int theme_load(void){char p[PATH_CAP],b[8],e[64];size_t got=0;if(!join(p,sizeof p,home_path(),".fsv-ng-theme")||!read_data(p,b,sizeof b,&got,e,sizeof e)||got!=2||b[1]!='\n'||b[0]<'0'||b[0]>'3')return 0;return b[0]-'0';}
int theme_save(int id){char p[PATH_CAP],b[2]={(char)('0'+id),'\n'};if(id<0||id>3||!join(p,sizeof p,home_path(),".fsv-ng-theme"))return 0;int ok=0;
#ifdef _WIN32
wchar_t w[PATH_CAP];if(!wide(p,w,PATH_CAP))return 0;HANDLE h=CreateFileW(w,GENERIC_WRITE,0,NULL,OPEN_ALWAYS,FILE_FLAG_OPEN_REPARSE_POINT,NULL);
if(h!=INVALID_HANDLE_VALUE){BY_HANDLE_FILE_INFORMATION a;DWORD n=0;if(GetFileType(h)==FILE_TYPE_DISK&&GetFileInformationByHandle(h,&a)&&a.nNumberOfLinks==1&&!(a.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)))ok=WriteFile(h,b,2,&n,NULL)&&n==2&&SetEndOfFile(h);CloseHandle(h);}
#else
int fd=open(p,O_WRONLY|O_CREAT|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC,0600);if(fd>=0){struct stat st;if(!fstat(fd,&st)&&S_ISREG(st.st_mode)&&st.st_nlink==1)ok=write(fd,b,2)==2&&!ftruncate(fd,2);close(fd);}
#endif
return ok;}

/* Rank immediate regular files and directories by observed logical bytes;
 * stable ties use name, then node index. O(children * cap), no extra scans. */
int largest_children(const Scan*s,int parent,int*out,int cap){
 if(!s||!out||cap<1||parent<0||parent>=s->count||s->nodes[parent].kind!=F_DIR)return 0;
 int count=0;
 for(int i=s->nodes[parent].first;i>=0&&i<s->count;i=s->nodes[i].next){
  const Node *v=&s->nodes[i];if(v->kind!=F_DIR&&v->kind!=FILE_NODE)continue;
  int k=0;for(;k<count;k++){const Node *a=&s->nodes[out[k]];if(v->size>a->size||(v->size==a->size&&strcmp(v->name,a->name)<0))break;}
  if(k>=cap)continue;if(count<cap)count++;
  for(int j=count-1;j>k;j--)out[j]=out[j-1];out[k]=i;
 }return count;
}
void face_axes(float nx,float ny,float nz,float x,float y,float z,float*u,float*v){
 if(ny>.5f||ny<-.5f){*u=x;*v=ny>.5f?z:-z;}
 else {*u=nz*x-nx*z;*v=-y;}
}
uint8_t path_color_key(const char*p){uint32_t h=2166136261u;const unsigned char*s=(const unsigned char*)p;while(*s){h^=*s++;h*=16777619u;}return (uint8_t)(h>>24);}
