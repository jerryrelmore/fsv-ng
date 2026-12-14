#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
#include "watch.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#define RMDIR(p) _rmdir(p)
static void wait_ms(void){Sleep(50);}
#else
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#define MKDIR(p) mkdir(p,0700)
#define RMDIR(p) rmdir(p)
static void wait_ms(void){struct timespec t={0,50000000};nanosleep(&t,NULL);}
#endif
int main(void){const char*root="fsv-watch-fixture";if(MKDIR(root))return 1;Scan*s=scan_path(root,100);if(!s||s->count!=1)return 2;watch_set(s);FILE*f=fopen("fsv-watch-fixture/new.txt","wb");if(!f)return 3;fputs("new",f);fclose(f);int found=0;for(int i=0;i<60;i++){if(watch_changed()){found=1;break;}wait_ms();}watch_close();scan_free(s);remove("fsv-watch-fixture/new.txt");RMDIR(root);if(!found)fprintf(stderr,"No native directory notification\n");return found?0:4;}
