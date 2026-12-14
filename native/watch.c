#include "watch.h"
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
static HANDLE handle=INVALID_HANDLE_VALUE;
void watch_close(void){if(handle!=INVALID_HANDLE_VALUE)FindCloseChangeNotification(handle);handle=INVALID_HANDLE_VALUE;}
void watch_set(const Scan*s){watch_close();if(!s||!s->count||!strncmp(s->root,"sftp://",7))return;wchar_t path[PATH_CAP];if(MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s->root,-1,path,PATH_CAP))handle=FindFirstChangeNotificationW(path,TRUE,FILE_NOTIFY_CHANGE_FILE_NAME|FILE_NOTIFY_CHANGE_DIR_NAME|FILE_NOTIFY_CHANGE_SIZE|FILE_NOTIFY_CHANGE_LAST_WRITE|FILE_NOTIFY_CHANGE_ATTRIBUTES);}
int watch_changed(void){if(handle==INVALID_HANDLE_VALUE)return 0;if(WaitForSingleObject(handle,0)!=WAIT_OBJECT_0)return 0;if(!FindNextChangeNotification(handle))watch_close();return 1;}
#else
#include <sys/inotify.h>
#include <unistd.h>
#include <errno.h>
static int fd=-1;
void watch_close(void){if(fd>=0)close(fd);fd=-1;}
void watch_set(const Scan*s){watch_close();if(!s||!s->count||!strncmp(s->root,"sftp://",7))return;fd=inotify_init1(IN_NONBLOCK|IN_CLOEXEC);if(fd<0)return;int n=0;for(int i=0;i<s->count&&n<1024;i++)if(s->nodes[i].kind==F_DIR){if(inotify_add_watch(fd,s->nodes[i].path,IN_CREATE|IN_DELETE|IN_MOVED_FROM|IN_MOVED_TO|IN_CLOSE_WRITE|IN_MODIFY|IN_ATTRIB|IN_DELETE_SELF|IN_MOVE_SELF|IN_ONLYDIR|IN_DONT_FOLLOW)>=0)n++;}}
int watch_changed(void){if(fd<0)return 0;char b[16384];int changed=0;for(int i=0;i<8;i++){ssize_t n=read(fd,b,sizeof b);if(n>0){changed=1;continue;}if(n<0&&errno==EINTR)continue;break;}return changed;}
#endif
