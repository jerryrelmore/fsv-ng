#ifndef FSV_DUPLICATES_H
#define FSV_DUPLICATES_H
#include "core.h"
typedef struct DupJob DupJob;
typedef struct {
 int group; /* -1 if not an exact-match group */
 uint64_t waste; /* redundant logical bytes assigned to this entry/subtree */
 unsigned flags;
} DupEntry;
enum {DUP_HARDLINK=1,DUP_REMOTE=2,DUP_UNREADABLE=4,DUP_KEEPER=8,DUP_RECLAIM=16};
typedef struct {
 int first,count,kind; /* kind is FILE_NODE or F_DIR */
 uint64_t size,savings;
} DupGroup;
typedef struct {
 Scan *scan;
 DupEntry *entries;
 DupGroup *groups;
 int *members,*path_index;
 int group_count,member_count,file_groups,dir_groups,files,skipped,cache_hits,partial,canceled;
 uint64_t bytes_read,savings,logical_bytes;
 char error[256];
 void *private_data;
} DupResult;
enum {DUP_ENUM=1,DUP_METADATA,DUP_SAMPLE,DUP_HASH,DUP_VERIFY,DUP_DIRECTORIES,DUP_ACTION,DUP_FINISHED};
typedef struct {int stage,done,total,scanned,canceling;} DupProgress;
enum {DUP_REMOVE=1,DUP_SHARE_EXTENTS=2,DUP_EXPORT=3};
DupJob *dup_start(const char *roots,int use_cache);
DupJob *dup_export_start(const DupResult*,const char *path,int json);
int dup_normalize_path(const char*,char out[PATH_CAP]);
DupJob *dup_action_start(const DupResult*,int keeper,int victim,int action);
void dup_progress(DupJob*,DupProgress*);
void dup_cancel(DupJob*);
int dup_ready(DupJob*);
DupResult *dup_take(DupJob*);
int dup_action_take(DupJob*,char*,size_t);
void dup_free(DupResult*);
int dup_lookup(const DupResult*,const char*);
int dup_export(const DupResult*,const char *path,int json,char*,size_t);
#endif
