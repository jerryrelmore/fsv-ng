#include "core.h"
#include "duplicates.h"
#include "raylib.h"
#include "raymath.h"
#include "render_scene.h"
#include "image_preview.h"
#include "watch.h"
#include "walk.h"
#include "nav.h"
#include "layouts.h"
#include "media.h"
#include <time.h>
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MAX_BLOCKS 1800
#define SIDE 350
#define BAR 122
#define PI_F 3.14159265358979323846f
static Block blocks[MAX_BLOCKS];static int count,depth=2,tree,uniform,selected=-1,mode,live=1,scan_limit=50000;
static Scan *scene;static Job *job,*preview_job;static char open_path[PATH_CAP];static int ui_locked,modal_open_frame;static char location[PATH_CAP],current[PATH_CAP],pending[PATH_CAP],notice[512],history[12][PATH_CAP];
static int hist,refreshing,editing,scroll,preview,preview_scroll,confirm_open,captured;
static int theme_id,walk_elevated;static const char *theme_names[]={"Classic","Neon Grid","Data City","Cyberpunk"};
static const char *theme_keys[]={"classic","grid","city","cyberpunk"};
static int image_pending,media_pending,media_confirm,manage,manage_confirm,animate=1,show_signs=1,show_grid=1,show_map=1,shadow_level=2,color_mode,sort_mode=1,sort_desc=1;
static int *rows_list,rows_count;static double last_click;static int last_clicked=-1,click_in_view,last_click_region;static Vector2 click_start;
static Job *op_job;static FileOp op_choice;static Kind op_kind;static char slots[2][PATH_CAP],profiles[PROFILE_CAP][PATH_CAP];static int slot_active,profile_count,show_profiles;
static char op_src[PATH_CAP],op_dst[PATH_CAP],media_path[PATH_CAP],copy_path[PATH_CAP];static double watch_due;
static Block anim_from[MAX_BLOCKS*2],anim_to[MAX_BLOCKS*2],anim_blocks[MAX_BLOCKS*2];static int anim_count;static double anim_start;
static Font ui_font,mono_font,cyber_font;static int own_font,own_mono,own_cyber;static Texture2D image_tex;static float image_zoom=1;
static unsigned char *recent;static double recent_until;
static char activity[12][180];static int activity_count,show_activity;
static float yaw_goal=.8f,pitch_goal=.65f,dist_goal=48;static Vector3 target_goal;
static char text[16384],filter[128];static int filtering;static double next_scan;
static Vector3 target={0,0,0},eye={0,4,-12};static float yaw=.8f,pitch=.68f,dist=48,flyyaw=0,flypitch=0,scene_span=50;
static int speed_level=NAV_SPEED_DEFAULT,show_legend=1;
static DupResult *duplicates;
static DupJob *duplicate_job;
static int dup_open,dup_action,dup_cache=1,dup_stale,dup_confirm,dup_field;
static int dup_visual,dup_links,dup_isolate,dup_sort,dup_kind,dup_group=-1,dup_member=-1,dup_keeper=-1,dup_gscroll,dup_mscroll;
static int *dup_order,dup_order_count,dup_link_from[MAX_BLOCKS],dup_block_group[MAX_BLOCKS];
static char dup_roots[PATH_CAP*3],dup_export_path[PATH_CAP],dup_scene_root[PATH_CAP],dup_focus_path[PATH_CAP],dup_status[256];
static void dup_open_panel(void);
static void dup_poll(void);
static void duplicate_panel(int w,int h);
static Camera3D camera;static Rectangle minimap;static RenderTexture2D viewport;static int vw,vh,rw,rh;static int quality_mode=0,auto_level=0,slow_frames,fast_frames;static unsigned map_generation=1,map_cached;static RenderTexture2D map_cache;static int parent_block[MAX_BLOCKS];static unsigned rendered_frames;static int viewport_dirty=1,old_selection=-2,old_grid=-1;static unsigned old_revision;static Camera3D old_camera;
static float xmin,xmax,zmin,zmax;
static Color bg={15,22,32,255},panel={24,35,49,255},muted={154,177,194,255},accent={65,188,229,255};
static void rebuild(int frame);
static void fit(void);
static void enter_node(void);
static void reveal_node(void);
static void set_theme(int id,int save);
static void msg(const char*s){snprintf(notice,sizeof notice,"%s",s);}
static Font load_scene_font(const char *const *paths,Font fallback,int *owned){
 int codes[595],n=0;for(int c=32;c<=0x24f;c++)codes[n++]=c;codes[n++]=0x2026;codes[n++]=0x2190;codes[n++]=0x2191;codes[n++]=0x2192;
 for(int i=0;paths[i];i++)if(FileExists(paths[i])){Font f=LoadFontEx(paths[i],40,codes,n);if(f.texture.id&&f.texture.id!=GetFontDefault().texture.id){SetTextureFilter(f.texture,TEXTURE_FILTER_BILINEAR);*owned=1;return f;}}
 return fallback;
}
static void font_init(void){
const char *paths[]={
#ifdef _WIN32
"C:/Windows/Fonts/segoeui.ttf","C:/Windows/Fonts/arial.ttf",
#else
"/usr/share/fonts/truetype/ubuntu/Ubuntu-R.ttf","/usr/share/fonts/truetype/ubuntu/Ubuntu-Regular.ttf","/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf","/usr/share/fonts/truetype/liberation2/LiberationSans-Regular.ttf","/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
#endif
NULL};
ui_font=GetFontDefault();for(int i=0;paths[i];i++)if(FileExists(paths[i])){int codes[595],n=0;for(int c=32;c<=0x24f;c++)codes[n++]=c;codes[n++]=0x2026;codes[n++]=0x2190;codes[n++]=0x2191;codes[n++]=0x2192;Font f=LoadFontEx(paths[i],36,codes,n);if(f.texture.id&&f.texture.id!=GetFontDefault().texture.id){ui_font=f;own_font=1;SetTextureFilter(f.texture,TEXTURE_FILTER_BILINEAR);break;}}
}
static void scene_fonts_init(void){
 const char *mono[]={
#ifdef _WIN32
 "C:/Windows/Fonts/consolab.ttf","C:/Windows/Fonts/consola.ttf","C:/Windows/Fonts/courbd.ttf",
#else
 "/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf","/usr/share/fonts/truetype/liberation2/LiberationMono-Bold.ttf","/usr/share/fonts/truetype/liberation/LiberationMono-Bold.ttf",
#endif
 NULL};
 const char *cyber[]={
#ifdef _WIN32
 "C:/Windows/Fonts/seguisbi.ttf","C:/Windows/Fonts/segoeuiz.ttf","C:/Windows/Fonts/arialbi.ttf",
#else
 "/usr/share/fonts/truetype/dejavu/DejaVuSans-BoldOblique.ttf","/usr/share/fonts/truetype/liberation2/LiberationSans-BoldItalic.ttf","/usr/share/fonts/truetype/liberation/LiberationSans-BoldItalic.ttf","/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
#endif
 NULL};
 mono_font=load_scene_font(mono,ui_font,&own_mono);cyber_font=load_scene_font(cyber,mono_font,&own_cyber);
}
static Font building_font(void){return theme_id==3?cyber_font:theme_id?mono_font:ui_font;}
static void text_draw(const char*s,int x,int y,int size,Color c){DrawTextEx(ui_font,s,(Vector2){(float)x,(float)y},(float)size,.2f,c);}
static int text_width(const char*s,int size){return (int)ceilf(MeasureTextEx(ui_font,s,(float)size,.2f).x);}
#define DrawText text_draw
#define MeasureText text_width
static void log_event(const char*s){if(activity_count==12){memmove(activity,activity+1,11*sizeof activity[0]);activity_count--;}snprintf(activity[activity_count++],sizeof activity[0],"%s",s);}
static int button(Rectangle r,const char *s,int active){int hover=CheckCollisionPointRec(GetMousePosition(),r);DrawRectangleRounded(r,.23f,5,active?(Color){36,101,131,255}:hover?(Color){51,72,92,255}:(Color){35,49,64,255});int size=15;while(size>12&&MeasureText(s,size)>r.width-10)size--;DrawText(s,(int)(r.x+(r.width-MeasureText(s,size))/2),(int)(r.y+(r.height-size)/2),size,RAYWHITE);return !ui_locked&&hover&&IsMouseButtonPressed(MOUSE_BUTTON_LEFT);}
static void label_fit(const char*s,int x,int y,int w,int size,Color c){if(w<=0)return;if(MeasureText(s,size)<=w){DrawText(s,x,y,size,c);return;}char buf[1024];snprintf(buf,sizeof buf,"%s",s);size_t n=strlen(buf);while(n&&MeasureText(buf,size)+MeasureText("…",size)>w){do{n--;}while(n&&((unsigned char)buf[n]&0xc0)==0x80);buf[n]=0;}DrawText(buf,x,y,size,c);DrawText("…",x+MeasureText(buf,size),y,size,c);}
static int dup_scene_lookup(int i){
 if(!duplicates||!scene||i<0||i>=scene->count)return -1;const char*p=scene->nodes[i].path;
 int id=dup_lookup(duplicates,p);if(id>=0||!*dup_scene_root)return id;
 size_t n=strlen(scene->root);if(strncmp(p,scene->root,n))return -1;
 const char*tail=p+n;char full[PATH_CAP];size_t rootlen=strlen(dup_scene_root);
 if(*tail&&tail[0]!='/'&&tail[0]!='\\'&&rootlen&&dup_scene_root[rootlen-1]!='/'&&dup_scene_root[rootlen-1]!='\\'){
  if(snprintf(full,sizeof full,"%s/%s",dup_scene_root,tail)>=(int)sizeof full)return -1;
 }else if(snprintf(full,sizeof full,"%s%s",dup_scene_root,tail)>=(int)sizeof full)return -1;
 return dup_lookup(duplicates,full);
}
static Color dup_group_color(int g){return ColorFromHSV(fmodf((float)(g%4096)*137.50776f,360.f),.72f,.96f);}
static Color dup_color(int id){
 if(id<0||!duplicates||!duplicates->entries)return (Color){59,70,84,255};
 DupEntry*e=duplicates->entries+id;
 if(dup_visual==1)return e->group>=0?dup_group_color(e->group):(Color){59,70,84,255};
 if(!e->waste)return (Color){59,70,84,255};
 float v=Clamp(log10f(1.f+(float)e->waste)/fmaxf(1,log10f(1.f+(float)duplicates->savings)),0,1);
 return ColorLerp((Color){250,202,55,255},(Color){255,45,74,255},v);
}
static Color base_color(int i){if(i<0)return (Color){204,99,99,255};Node*n=&scene->nodes[i];if(dup_visual&&duplicates)return dup_color(dup_scene_lookup(i));if(recent&&recent[i]&&GetTime()<recent_until)return recent[i]==1?(Color){88,220,150,255}:(Color){245,184,79,255};if(color_mode==1){float x=Clamp(log10f(1.f+(float)n->size)/11.f,0,1);return ColorLerp((Color){65,150,206,255},(Color){245,137,75,255},x);}if(color_mode==2){double stamp=(double)n->mtime;
#ifdef _WIN32
if(strncmp(current,"sftp://",7))stamp=stamp/10000000.0-11644473600.0;
#endif
float x=(float)Clamp((float)(difftime(time(NULL),(time_t)stamp)/2592000.),0,1);return ColorLerp((Color){100,217,155,255},(Color){81,105,154,255},x);}if(n->kind==F_DIR)return (Color){68,128,160,255};if(n->kind==LINK)return (Color){178,117,210,255};if(n->kind==OTHER)return GRAY;const char*ext=strrchr(n->name,'.');if(ext&&(!strcmp(ext,".png")||!strcmp(ext,".jpg")||!strcmp(ext,".jpeg")))return (Color){207,131,91,255};if(ext&&(!strcmp(ext,".mp4")||!strcmp(ext,".mp3")||!strcmp(ext,".mkv")))return (Color){179,104,156,255};if(ext&&(!strcmp(ext,".c")||!strcmp(ext,".py")||!strcmp(ext,".rs")||!strcmp(ext,".js")))return (Color){101,188,143,255};return (Color){101,157,211,255};}
static Color node_color(int i){return i==selected?(Color){255,208,92,255}:base_color(i);}
static int cmp_rows(const void *a,const void *b){int i=*(const int*)a,j=*(const int*)b;Node*x=&scene->nodes[i],*y=&scene->nodes[j];if((x->kind==F_DIR)!=(y->kind==F_DIR))return x->kind==F_DIR?-1:1;int r=0;if(sort_mode==1)r=x->size<y->size?-1:x->size>y->size?1:0;else if(sort_mode==2)r=x->mtime<y->mtime?-1:x->mtime>y->mtime?1:0;if(!r)r=strcmp(x->name,y->name);return sort_desc?-r:r;}
static void sort_rows(void){free(rows_list);rows_list=NULL;rows_count=0;if(!scene||!scene->count)return;rows_list=malloc((size_t)scene->count*sizeof(int));if(!rows_list)return;for(int i=scene->nodes[0].first;i>=0;i=scene->nodes[i].next)rows_list[rows_count++]=i;qsort(rows_list,rows_count,sizeof(int),cmp_rows);}
static void close_preview(void){preview=0;media_confirm=0;media_close();if(image_tex.id){UnloadTexture(image_tex);image_tex=(Texture2D){0};}image_zoom=1;}
static void bounds(void){xmin=zmin=1e30f;xmax=zmax=-1e30f;for(int i=0;i<count;i++){Block*b=&blocks[i];xmin=fminf(xmin,b->x-b->w/2);xmax=fmaxf(xmax,b->x+b->w/2);zmin=fminf(zmin,b->z-b->d/2);zmax=fmaxf(zmax,b->z+b->d/2);}if(!count){xmin=zmin=-10;xmax=zmax=10;}scene_span=fmaxf(10,fmaxf(xmax-xmin,zmax-zmin));}
static void fit(void){target_goal=(Vector3){(xmin+xmax)/2,0,(zmin+zmax)/2};dist_goal=scene_span*1.6f;yaw_goal=.8f;pitch_goal=tree==LAYOUT_TOPOLOGY?1.45f:.65f;mode=0;walk_elevated=0;if(captured){EnableCursor();captured=0;}}
static void apply_walk_pose(WalkPose p){eye=(Vector3){p.x,p.y,p.z};}
typedef struct {int group,block;} DupVisible;
static int dup_visible_cmp(const void*a,const void*b){const DupVisible*x=a,*y=b;return x->group!=y->group?(x->group<y->group?-1:1):x->block-y->block;}
static void dup_prepare_scene(void){
 dup_scene_root[0]=0;
 if(duplicates&&scene)dup_normalize_path(scene->root,dup_scene_root);
 if(duplicates&&dup_isolate&&scene&&duplicates->entries){
  unsigned char*keep=calloc((size_t)scene->count,1);
  if(keep){for(int i=scene->count-1;i>=0;i--){int d=dup_scene_lookup(i);if(d>=0&&duplicates->entries[d].group>=0)keep[i]=1;if(keep[i]&&scene->nodes[i].parent>=0)keep[scene->nodes[i].parent]=1;}
   int n=0;for(int i=0;i<count;i++)if(keep[blocks[i].node])blocks[n++]=blocks[i];count=n;free(keep);}
 }
 DupVisible list[MAX_BLOCKS];int n=0;
 for(int i=0;i<count;i++){dup_link_from[i]=-1;dup_block_group[i]=-1;
  if(duplicates&&dup_links){int d=dup_scene_lookup(blocks[i].node);if(d>=0&&duplicates->entries[d].group>=0&&scene->nodes[blocks[i].node].kind==FILE_NODE){int g=duplicates->entries[d].group;dup_block_group[i]=g;list[n++]=(DupVisible){g,i};}}
 }
 qsort(list,(size_t)n,sizeof *list,dup_visible_cmp);
 for(int i=0;i<n;){int end=i+1;while(end<n&&list[end].group==list[i].group){dup_link_from[list[end].block]=list[i].block;end++;}i=end;}
 renderer_analysis(dup_visual&&duplicates);
}
static Vector3 dup_block_center(const Block*b){float x=b->x,z=b->z;if(b->segments&&b->inner>0){float a=b->start+b->sweep*.5f,r=(b->inner+b->outer)*.5f;x=r*cosf(a);z=r*sinf(a);}return (Vector3){x,b->y+b->h*.5f,z};}
static void dup_draw_links(void){
 if(!dup_links||!duplicates)return;for(int i=0;i<count;i++){int j=dup_link_from[i];if(j<0)continue;
  Vector3 a=dup_block_center(blocks+i),b=dup_block_center(blocks+j);a.y+=.18f;b.y+=.18f;Color c=dup_group_color(dup_block_group[i]);DrawLine3D(a,b,c);
 }
}
static void rebuild(int frame){map_generation++;anim_count=0;renderer_animation(0);count=make_layout(scene,blocks,MAX_BLOCKS,depth,tree,uniform);dup_prepare_scene();bounds();
for(int i=0;i<count;i++)parent_block[i]=-1;if((tree==LAYOUT_TREE||tree==LAYOUT_TOPOLOGY)&&scene&&count){int *indices=malloc((size_t)scene->count*sizeof(int));if(indices){for(int i=0;i<scene->count;i++)indices[i]=-1;for(int i=0;i<count;i++)indices[blocks[i].node]=i;for(int i=0;i<count;i++){int parent=scene->nodes[blocks[i].node].parent;if(parent>=0)parent_block[i]=indices[parent];}free(indices);}}if(mode==1&&!frame)apply_walk_pose(walk_elevated?walk_air_reconcile(blocks,count,(WalkPose){eye.x,eye.y,eye.z}):walk_reconcile(blocks,count,(WalkPose){eye.x,eye.y,eye.z}));renderer_data(scene,blocks,count,building_font());if(scene)renderer_rebuild(blocks,count,base_color,xmin,xmax,zmin,zmax);if(frame){fit();target=target_goal;dist=dist_goal;yaw=yaw_goal;pitch=pitch_goal;}}
static void set_theme(int id,int save){if(id<0||id>3)return;theme_id=id;
if(id==0){bg=(Color){15,22,32,255};panel=(Color){24,35,49,255};muted=(Color){154,177,194,255};accent=(Color){65,188,229,255};}
else if(id==1){bg=(Color){1,7,14,255};panel=(Color){8,24,37,255};muted=(Color){138,192,208,255};accent=(Color){43,220,255,255};}
else if(id==2){bg=(Color){1,3,10,255};panel=(Color){8,15,34,255};muted=(Color){159,184,230,255};accent=(Color){84,163,255,255};}
else {bg=(Color){9,13,23,255};panel=(Color){24,18,37,255};muted=(Color){185,174,209,255};accent=(Color){255,72,154,255};}
renderer_theme(id);rebuild(0);viewport_dirty=1;if(save&&!theme_save(id))msg("Theme changed; preference could not be saved.");}
static Block tiny(Block b){b.y-=b.h*.5f;b.h=.02f;b.y+=.01f;b.w=fmaxf(.02f,b.w*.15f);b.d=fmaxf(.02f,b.d*.15f);return b;}
static void sort_snapshot(Scan*s,int*ids);
static int lookup_snapshot(Scan*s,int*ids,const char*p);
static void transition(Scan*old,Block*before,int n){
if(!animate||mode==1||tree==LAYOUT_RADIAL||dup_visual||dup_links||dup_isolate||!old||!scene||!n||!count)return;
int *ids=malloc((size_t)old->count*sizeof(int)),*block_ids=malloc((size_t)old->count*sizeof(int));if(!ids||!block_ids){free(ids);free(block_ids);return;}for(int i=0;i<old->count;i++){ids[i]=i;block_ids[i]=-1;}sort_snapshot(old,ids);for(int i=0;i<n;i++)block_ids[before[i].node]=i;
int changed=0;unsigned char seen[MAX_BLOCKS]={0};anim_count=count;
for(int i=0;i<count;i++){Block b=blocks[i];anim_to[i]=b;anim_from[i]=tiny(b);int found=0;const char*p=scene->nodes[b.node].path;int id=lookup_snapshot(old,ids,p);int j=id>=0?block_ids[id]:-1;if(j>=0){anim_from[i]=before[j];anim_from[i].node=b.node;seen[j]=1;found=1;}
Block a=anim_from[i];if(!found||fabsf(a.x-b.x)+fabsf(a.y-b.y)+fabsf(a.z-b.z)+fabsf(a.w-b.w)+fabsf(a.h-b.h)+fabsf(a.d-b.d)>.01f)changed=1;}
if(!scene->partial)for(int j=0;j<n&&anim_count<MAX_BLOCKS*2;j++)if(!seen[j]){Block a=before[j];a.node=-1;anim_from[anim_count]=a;anim_to[anim_count++]=tiny(a);changed=1;}
free(ids);free(block_ids);if(!changed){anim_count=0;return;}anim_start=GetTime();renderer_animation(1);}
static void animation_tick(void){if(!anim_count)return;float t=(float)((GetTime()-anim_start)/.42);if(t>=1||mode==1||!animate){anim_count=0;renderer_animation(0);renderer_rebuild(blocks,count,base_color,xmin,xmax,zmin,zmax);return;}
t=Clamp(t,0,1);t=t*t*(3-2*t);for(int i=0;i<anim_count;i++){Block a=anim_from[i],b=anim_to[i];anim_blocks[i]=(Block){Lerp(a.x,b.x,t),Lerp(a.y,b.y,t),Lerp(a.z,b.z,t),Lerp(a.w,b.w,t),Lerp(a.h,b.h,t),Lerp(a.d,b.d,t),b.node};}renderer_rebuild(anim_blocks,anim_count,base_color,xmin,xmax,zmin,zmax);}
static void start(const char*p,int refresh,int remember){if(job){msg("A scan is already running.");return;}if(!p||!*p)return;char tmp[PATH_CAP];snprintf(tmp,sizeof tmp,"%s",p);if(remember&&scene&&strcmp(current,tmp)){if(hist==12){memmove(history,history+1,11*sizeof history[0]);hist--;}snprintf(history[hist++],PATH_CAP,"%s",current);}snprintf(pending,sizeof pending,"%s",tmp);job=job_start(tmp,scan_limit);refreshing=refresh;if(!job)msg("Could not start scanner.");else msg(refresh?"Refreshing filesystem...":"Scanning filesystem...");}
static Scan *snapshot_sort;
static int snapshot_cmp(const void*a,const void*b){return strcmp(snapshot_sort->nodes[*(const int*)a].path,snapshot_sort->nodes[*(const int*)b].path);}
static void sort_snapshot(Scan*s,int*ids){snapshot_sort=s;qsort(ids,s->count,sizeof(int),snapshot_cmp);}
static int lookup_snapshot(Scan*s,int*ids,const char*p){int a=0,b=s->count;while(a<b){int m=(a+b)/2,c=strcmp(s->nodes[ids[m]].path,p);if(!c)return ids[m];if(c<0)a=m+1;else b=m;}return -1;}
static int same_snapshot(const Scan*a,const Scan*b){if(!a||!b||a->count!=b->count||a->partial!=b->partial||strcmp(a->root,b->root))return 0;for(int i=0;i<a->count;i++){const Node*x=a->nodes+i,*y=b->nodes+i;if(x->size!=y->size||x->mtime!=y->mtime||x->kind!=y->kind||x->partial!=y->partial||x->parent!=y->parent||x->first!=y->first||x->next!=y->next||strcmp(x->path,y->path))return 0;}return 1;}
static void poll_scan(void){if(job&&job_ready(job)){Scan*s=job_take(job);job=NULL;if(refreshing&&same_snapshot(scene,s)){scan_free(s);next_scan=GetTime()+30;msg("Filesystem unchanged.");return;}if(s&&s->count){char old[PATH_CAP]="";int prev=scene?scene->count:0;uint64_t bytes=scene&&prev?scene->nodes[0].size:0;if(refreshing&&scene&&selected>=0&&selected<scene->count)snprintf(old,sizeof old,"%s",scene->nodes[selected].path);free(recent);recent=NULL;if(refreshing&&scene&&!strcmp(current,pending)){recent=calloc((size_t)s->count,1);int changes=0;
if(recent){/* Sort snapshot paths once, then use binary search for O(n log n) diff. */
int *old_ids=malloc((size_t)scene->count*sizeof(int));if(old_ids){for(int z=0;z<scene->count;z++)old_ids[z]=z;sort_snapshot(scene,old_ids);
for(int z=1;z<s->count;z++){Node *v=&s->nodes[z];int old_id=lookup_snapshot(scene,old_ids,v->path);if(old_id<0&&!scene->partial){recent[z]=1;changes++;if(changes<=8)log_event(TextFormat("Created: %s",v->name));}else if(old_id>=0&&(v->kind!=scene->nodes[old_id].kind||v->mtime!=scene->nodes[old_id].mtime||(!v->partial&&!scene->nodes[old_id].partial&&v->size!=scene->nodes[old_id].size))){recent[z]=2;changes++;if(changes<=8)log_event(TextFormat("Modified: %s",v->name));}}
free(old_ids);if(!s->partial){int *new_ids=malloc((size_t)s->count*sizeof(int));if(new_ids){for(int z=0;z<s->count;z++)new_ids[z]=z;sort_snapshot(s,new_ids);for(int z=1;z<scene->count;z++)if(lookup_snapshot(s,new_ids,scene->nodes[z].path)<0){changes++;if(changes<=8)log_event(TextFormat("Deleted: %s",scene->nodes[z].name));}free(new_ids);}}
if(changes>8)log_event(TextFormat("... %d additional changes",changes-8));}recent_until=GetTime()+8;}}
Scan*old_scene=scene;Block before[MAX_BLOCKS];int before_n=count;int can_animate=refreshing&&scene&&!strcmp(current,pending)&&!anim_count;if(can_animate)memcpy(before,blocks,(size_t)count*sizeof(Block));scene=s;sort_rows();last_clicked=-1;selected=*old?find_node(scene,old):-1;snprintf(current,sizeof current,"%s",pending);if(!editing)snprintf(location,sizeof location,"%s",current);rebuild(!refreshing);if(can_animate)transition(old_scene,before,before_n);scan_free(old_scene);if(watch_changed()&&live)watch_due=GetTime()+.7;watch_set(scene);if(!refreshing){scroll=0;close_preview();activity_count=0;}snprintf(slots[slot_active],PATH_CAP,"%s",current);snprintf(notice,sizeof notice,"%s%d entries, %s%s",refreshing?"Refreshed: ":"",s->count,s->partial?"partial scan (limits or inaccessible paths)":"complete scan",refreshing&&(prev!=s->count||bytes!=s->nodes[0].size)?" (changes detected)":"");}else{msg(s&&*s->error?s->error:"Scan failed.");scan_free(s);}next_scan=GetTime()+30;}}
static void preview_media_start(void){media_confirm=0;media_pending=1;preview_job=media_start(media_path);if(!preview_job){media_pending=0;snprintf(text,sizeof text,"Could not start media preview.");}}
static void enter_node(void){if(captured){EnableCursor();captured=0;}if(!scene||selected<0||selected>=scene->count)return;Node*n=&scene->nodes[selected];if(n->kind==F_DIR)start(n->path,0,1);else if(n->kind==FILE_NODE){if(preview_job){msg("A preview read is already running.");return;}close_preview();preview=1;preview_scroll=0;snprintf(text,sizeof text,"Loading bounded preview...");if(media_kind(n->path)){snprintf(media_path,sizeof media_path,"%s",n->path);if(!strncmp(n->path,"sftp://",7)){media_confirm=1;snprintf(text,sizeof text,"Preview downloads up to 64 MiB into memory.");}else preview_media_start();return;}image_pending=image_extension(n->path);preview_job=image_pending?image_start(n->path):preview_start(n->path);if(!preview_job)snprintf(text,sizeof text,"Could not start preview.");}else msg("Links and special files are not opened.");}
static void reveal_node(void){
 if(!scene||selected<0||selected>=scene->count)return;
 if(captured){EnableCursor();captured=0;}
 Node*n=&scene->nodes[selected];
 if(!strncmp(n->path,"sftp://",7)){msg("Remote location: use the in-app browser.");enter_node();return;}
 char path[PATH_CAP];if(!explorer_path(scene,selected,path,sizeof path)){msg("Select a regular file or directory to reveal.");return;}
 if(open_directory(path))msg("Opening containing location in the system file manager.");else msg("Could not open directory in the system file manager.");
}
static Vector3 direction(void){NavVec d=nav_forward(flyyaw,flypitch);return (Vector3){d.x,d.y,d.z};}
static Vector3 orbit_offset(float y,float p,float d){return (Vector3){d*sinf(y)*cosf(p),d*sinf(p),d*cosf(y)*cosf(p)};}
static void switch_mode(int m){
 m=m==1?1:0; // Orbit and Fly are the same unrestricted camera.
 if(m==mode)return;if(captured){EnableCursor();captured=0;}
 if(m==1){
  Vector3 pos=Vector3Add(target,orbit_offset(yaw,pitch,dist));
  flyyaw=yaw+PI_F;flypitch=-pitch;
  WalkPose land=walk_land(blocks,count,pos.x,pos.z);
  eye=(Vector3){pos.x,fmaxf(pos.y,land.y),pos.z};walk_elevated=eye.y>land.y+.01f;
  anim_count=0;renderer_animation(0);if(scene)renderer_rebuild(blocks,count,base_color,xmin,xmax,zmin,zmax);
 }else{
  yaw=yaw_goal=flyyaw-PI_F;pitch=pitch_goal=-flypitch;
  target=target_goal=Vector3Add(eye,Vector3Scale(direction(),dist));
 }
 mode=m;
}
static BoundingBox box(Block*b){return (BoundingBox){{b->x-b->w/2,b->y-b->h/2,b->z-b->d/2},{b->x+b->w/2,b->y+b->h/2,b->z+b->d/2}};}
static int pick_surface(Ray r,Vector3 *point){
 float best=INFINITY;int found=-1;
 for(int i=0;i<count;i++){Block*b=&blocks[i];RayCollision c=GetRayCollisionBox(r,box(b));if(!c.hit)continue;
  float t=b->segments?radial_ray(b,r.position.x,r.position.y,r.position.z,r.direction.x,r.direction.y,r.direction.z):c.distance;
  if(t>=0&&t<best){best=t;found=b->node;}
 }
 if(found>=0&&point)*point=Vector3Add(r.position,Vector3Scale(r.direction,best));
 return found;
}
static int pick(Ray r){return pick_surface(r,NULL);}
static Vector2 map_point(float x,float z){float span=fmaxf(1,scene_span);return (Vector2){minimap.x+minimap.width/2+(x-(xmin+xmax)/2)/span*(minimap.width-12),minimap.y+minimap.height/2+(z-(zmin+zmax)/2)/span*(minimap.height-12)};}
static int quality_level(void){return quality_mode?quality_mode-1:auto_level;}
static Rectangle legend_rect(int w){return (Rectangle){w-258,BAR+(show_map?195:10),248,274};}
static Rectangle speed_rect(int h){return (Rectangle){SIDE+12,h-85,432,28};}
static void controls(int w,int h){
 Vector2 mouse=GetMousePosition(),delta=GetMouseDelta();
 int view=mouse.x>SIDE&&mouse.y>BAR&&mouse.y<h-28&&!CheckCollisionPointRec(mouse,speed_rect(h))&&(!show_legend||!CheckCollisionPointRec(mouse,legend_rect(w)))&&(!show_map||!CheckCollisionPointRec(mouse,minimap));
 float dt=fminf(GetFrameTime(),.05f);
 if(!IsWindowFocused()&&captured){EnableCursor();captured=0;}
 int active=IsWindowFocused()&&!editing&&!filtering&&!preview&&!confirm_open&&!manage&&!manage_confirm&&!show_profiles&&!dup_open;
 if(active){
  if(IsKeyPressed(KEY_F8)){dup_open_panel();return;}
  if(IsKeyPressed(KEY_T))set_theme((theme_id+1)%4,1);
  if(IsKeyPressed(KEY_HOME)||IsKeyPressed(KEY_F))fit();
  if(IsKeyPressed(KEY_P)){quality_mode=(quality_mode+1)%4;slow_frames=fast_frames=0;viewport_dirty=1;}
  if(IsKeyPressed(KEY_M))show_map=!show_map;if(IsKeyPressed(KEY_G))show_grid=!show_grid;
  if(IsKeyPressed(KEY_V))switch_mode(mode==1?0:1);
  if(IsKeyPressed(KEY_LEFT_BRACKET))speed_level=nav_speed_step(speed_level,-1);
  if(IsKeyPressed(KEY_RIGHT_BRACKET))speed_level=nav_speed_step(speed_level,1);
  if(IsKeyPressed(KEY_K)){show_legend=!show_legend;if(show_legend)show_activity=0;}
  if(IsKeyPressed(KEY_ESCAPE)&&captured){EnableCursor();captured=0;}
  if(IsKeyPressed(KEY_L)){if(captured)EnableCursor();else DisableCursor();captured=!captured;}
  if(IsKeyPressed(KEY_R)&&!mode)start(current,1,0);
  int shift=IsKeyDown(KEY_LEFT_SHIFT)||IsKeyDown(KEY_RIGHT_SHIFT);
  int fine=IsKeyDown(KEY_LEFT_CONTROL)||IsKeyDown(KEY_RIGHT_CONTROL);
  float wheel=(view||captured)?GetMouseWheelMove():0,boost=shift?3.f:1.f;
  if(mode==1&&wheel!=0){int steps=(int)fminf(6,ceilf(fabsf(wheel)));for(int j=0;j<steps;j++)speed_level=nav_speed_step(speed_level,wheel>0?1:-1);}
  float speed=9.f*nav_speed_multiplier(speed_level);
  if(mode==0){
   // Left drag orbits a focus point. Right drag or captured mouse-look
   // turns around the eye, and wheel/WASD translate the eye AND focus.
   Vector3 pos=Vector3Add(target,orbit_offset(yaw,pitch,dist));
   if(captured||(view&&IsMouseButtonDown(MOUSE_BUTTON_RIGHT))){
    yaw=yaw_goal=yaw-delta.x*.0035f;
    pitch=pitch_goal=Clamp(pitch+delta.y*.0035f,-1.53f,1.53f);
    target=target_goal=Vector3Subtract(pos,orbit_offset(yaw,pitch,dist));
   }else if(view&&IsMouseButtonDown(MOUSE_BUTTON_LEFT)){
    yaw=yaw_goal=yaw-delta.x*.007f;pitch=pitch_goal=Clamp(pitch+delta.y*.006f,-1.53f,1.53f);
   }
   if(IsKeyDown(KEY_LEFT))yaw_goal+=dt;if(IsKeyDown(KEY_RIGHT))yaw_goal-=dt;
   float ease=1-expf(-dt*16);
   yaw=Lerp(yaw,yaw_goal,ease);pitch=Lerp(pitch,pitch_goal,ease);dist=Lerp(dist,dist_goal,ease);
   if(fabsf(yaw-yaw_goal)<.00001f)yaw=yaw_goal;if(fabsf(pitch-pitch_goal)<.00001f)pitch=pitch_goal;
   if(fabsf(dist-dist_goal)<.0001f)dist=dist_goal;
   Vector3 forward=Vector3Normalize(Vector3Negate(orbit_offset(yaw,pitch,1))),right=Vector3Normalize(Vector3CrossProduct(forward,(Vector3){0,1,0}));
   if(wheel!=0&&shift){
    // Conventional centered zoom: cancel any unfinished cursor pan and
    // preserve the current center. Accumulate successive zoom ticks.
    if(Vector3DistanceSqr(target,target_goal)>.00000001f)dist_goal=dist;
    target_goal=target;
    dist_goal=nav_center_zoom(dist_goal,wheel,fine);
   }else if(wheel!=0){
    pos=Vector3Add(target,orbit_offset(yaw,pitch,dist));
    Camera3D view_camera={0};view_camera.position=pos;view_camera.target=target;view_camera.up=(Vector3){0,1,0};view_camera.fovy=65;view_camera.projection=CAMERA_PERSPECTIVE;
    Vector2 cursor=captured?(Vector2){vw*.5f,vh*.5f}:(Vector2){mouse.x-SIDE,mouse.y-BAR};
    Ray ray=GetScreenToWorldRayEx(cursor,view_camera,vw,vh);Vector3 hit;
    if(pick_surface(ray,&hit)<0){
     float t=fabsf(ray.direction.y)>.0001f?-pos.y/ray.direction.y:-1;
     if(t<.08f||t>fmaxf(scene_span*20,dist*4))t=dist/fmaxf(.1f,Vector3DotProduct(ray.direction,forward));
     hit=Vector3Add(pos,Vector3Scale(ray.direction,t));
    }
    // Pan in the camera plane and dolly along its existing viewing axis.
    // Both target and distance ease together; yaw and pitch are untouched.
    // Use the pending destination eye so rapid wheel ticks accumulate
    // rather than discarding unfinished zoom motion.
    Vector3 goal_eye=Vector3Add(target_goal,orbit_offset(yaw,pitch,dist_goal));
    float queued_depth=Vector3DotProduct(Vector3Subtract(hit,goal_eye),forward);
    if(queued_depth<.08f)goal_eye=pos;
    dist_goal=nav_pan_zoom_depth((NavVec){goal_eye.x,goal_eye.y,goal_eye.z},(NavVec){hit.x,hit.y,hit.z},(NavVec){forward.x,forward.y,forward.z},wheel,fine);
    target_goal=hit;
   }
   Vector3 move={0};if(IsKeyDown(KEY_W))move=Vector3Add(move,forward);if(IsKeyDown(KEY_S))move=Vector3Subtract(move,forward);
   if(IsKeyDown(KEY_D))move=Vector3Add(move,right);if(IsKeyDown(KEY_A))move=Vector3Subtract(move,right);
   if(IsKeyDown(KEY_SPACE))move.y++;if(IsKeyDown(KEY_Q))move.y--;
   if(Vector3LengthSqr(move)>0){move=Vector3Scale(Vector3Normalize(move),dt*speed*boost);target=Vector3Add(target,move);target_goal=Vector3Add(target_goal,move);}
   target=Vector3Lerp(target,target_goal,ease);if(Vector3DistanceSqr(target,target_goal)<.00000001f)target=target_goal;
   camera.position=Vector3Add(target,orbit_offset(yaw,pitch,dist));camera.target=target;
  }else{
   if(captured||(view&&IsMouseButtonDown(MOUSE_BUTTON_RIGHT))){flyyaw-=delta.x*.0035f;flypitch=Clamp(flypitch-delta.y*.0035f,-1.5f,1.5f);}
   Vector3 f=direction();f.y=0;f=Vector3Normalize(f);Vector3 right={-cosf(flyyaw),0,sinf(flyyaw)},move={0};
   if(IsKeyDown(KEY_W))move=Vector3Add(move,f);if(IsKeyDown(KEY_S))move=Vector3Subtract(move,f);if(IsKeyDown(KEY_D))move=Vector3Add(move,right);if(IsKeyDown(KEY_A))move=Vector3Subtract(move,right);
   move=Vector3Scale(Vector3Normalize(move),dt*speed*boost*.45f);
   float dy=(IsKeyDown(KEY_SPACE)?1.f:0.f)-(IsKeyDown(KEY_Q)?1.f:0.f);
   WalkPose p={eye.x,eye.y,eye.z};
   if(dy){if(dy>0)walk_elevated=1;p=walk_altitude(blocks,count,p,dy*dt*speed*boost);}
   if(walk_elevated){
    p=walk_air_move(blocks,count,p,move.x,move.z);
    if(dy<0){WalkPose ground=walk_land(blocks,count,p.x,p.z);if(fabsf(p.y-ground.y)<.001f)walk_elevated=0;}
   }else p=walk_move(blocks,count,p,move.x,move.z);
   apply_walk_pose(p);
   camera.position=eye;camera.target=Vector3Add(eye,direction());
  }
  if(!anim_count&&(IsKeyPressed(KEY_E)||(mode==1&&IsKeyPressed(KEY_R)))){Ray ray={camera.position,Vector3Normalize(Vector3Subtract(camera.target,camera.position))};selected=pick(ray);if(IsKeyPressed(KEY_E))enter_node();}
  if(show_map&&!captured&&CheckCollisionPointRec(mouse,minimap)&&IsMouseButtonPressed(MOUSE_BUTTON_LEFT)){
   float x=(mouse.x-minimap.x-minimap.width/2)/(minimap.width-12)*scene_span+(xmin+xmax)/2,z=(mouse.y-minimap.y-minimap.height/2)/(minimap.height-12)*scene_span+(zmin+zmax)/2;
   if(!mode){target_goal.x=x;target_goal.z=z;}
   else {apply_walk_pose(walk_land(blocks,count,x,z));walk_elevated=0;}
  }
  if(IsMouseButtonPressed(MOUSE_BUTTON_LEFT)){click_in_view=view&&!captured;click_start=mouse;}
  if(!anim_count&&click_in_view&&view&&!captured&&IsMouseButtonReleased(MOUSE_BUTTON_LEFT)&&Vector2Distance(click_start,mouse)<5){
   int id=pick(GetScreenToWorldRayEx((Vector2){mouse.x-SIDE,mouse.y-BAR},camera,vw,vh));selected=id;if(id>=0&&id==last_clicked&&last_click_region==1&&GetTime()-last_click<.4){reveal_node();last_clicked=-1;}else last_clicked=id;last_click_region=1;last_click=GetTime();click_in_view=0;
  }
 }
 // Always reconstruct the camera, even when a text field or modal has focus.
 if(mode){camera.position=eye;camera.target=Vector3Add(eye,direction());}
 else {camera.position=Vector3Add(target,orbit_offset(yaw,pitch,dist));camera.target=target;}
 camera.up=(Vector3){0,1,0};camera.fovy=65;camera.projection=CAMERA_PERSPECTIVE;
}
static void draw_selection(Block*b){if(b->node!=selected)return;if(!b->segments){DrawCubeWiresV((Vector3){b->x,b->y,b->z},(Vector3){b->w+.04f,b->h+.04f,b->d+.04f},YELLOW);return;}float y=b->y+b->h*.5f+.018f;for(int i=0;i<b->segments;i++){PolarPoint q[4];radial_quad(b,i,q);for(int k=0;k<4;k++){if((k==0&&i>0)||(k==2&&i+1<b->segments)||(k==3&&b->inner==0))continue;int j=(k+1)%4;DrawLine3D((Vector3){q[k].x,y,q[k].z},(Vector3){q[j].x,y,q[j].z},YELLOW);}}}
static void input_text(char*buf,size_t cap){int cp;while((cp=GetCharPressed())>0){int len=0;const char*s=CodepointToUTF8(cp,&len);size_t n=strlen(buf);if(n+(size_t)len<cap)memcpy(buf+n,s,(size_t)len+1);}if(IsKeyPressed(KEY_BACKSPACE)||IsKeyPressedRepeat(KEY_BACKSPACE)){size_t n=strlen(buf);if(n){do{n--;}while(n&&((unsigned char)buf[n]&0xc0)==0x80);buf[n]=0;}}if(IsKeyDown(KEY_LEFT_CONTROL)&&IsKeyPressed(KEY_A))buf[0]=0;if(IsKeyDown(KEY_LEFT_CONTROL)&&IsKeyPressed(KEY_V)){const char*s=GetClipboardText();if(s)snprintf(buf,cap,"%s",s);}}
static int ui_press(void){return !ui_locked&&IsMouseButtonPressed(MOUSE_BUTTON_LEFT);}
static int make_path(char*out,const char*root,const char*leaf){int k=snprintf(out,PATH_CAP,"%s%s%s",root,root[strlen(root)-1]=='/'||root[strlen(root)-1]=='\\'?"":"/",leaf);return k>0&&k<PATH_CAP;}
static void choose_operation(FileOp op){if(op_job){msg("A file operation is already running.");return;}if(!scene||!*current)return;
op_choice=op;op_dst[0]=0;op_src[0]=0;op_kind=OTHER;
if(op==OP_MKDIR||op==OP_CREATE){make_path(op_src,current,op==OP_MKDIR?"New folder":"New file.txt");op_kind=op==OP_MKDIR?F_DIR:FILE_NODE;}
else {if(selected<=0||selected>=scene->count){msg("Select a file or directory first.");return;}Node*n=&scene->nodes[selected];if(n->kind!=F_DIR&&n->kind!=FILE_NODE){msg("Links and special files are excluded.");return;}if(op==OP_COPY&&n->kind!=FILE_NODE){msg("Copy currently supports regular files only.");return;}op_kind=n->kind;snprintf(op_src,sizeof op_src,"%s",n->path);if(op==OP_COPY||op==OP_RENAME)snprintf(op_dst,sizeof op_dst,"%s%s",n->path,op==OP_COPY?".copy":"");}
manage_confirm=1;}
static void legend_row(int x,int y,Color c,const char *label){DrawRectangle(x,y+2,12,12,c);DrawText(label,x+20,y,14,RAYWHITE);}
static void draw_legend(int w){Rectangle r=legend_rect(w);int x=(int)r.x+12,y=(int)r.y+10;
DrawRectangleRec(r,ColorAlpha(panel,.97f));DrawRectangleLinesEx(r,1,muted);DrawText("Filesystem legend",x,y,17,accent);
if(button((Rectangle){r.x+r.width-53,r.y+5,46,25},"Hide",0))show_legend=0;
y+=30;if(dup_visual&&duplicates){DrawText(dup_visual==1?"Duplicate group colors":"Redundant logical bytes",x,y,15,muted);y+=25;legend_row(x,y,(Color){59,70,84,255},"No match / no waste");y+=22;if(dup_visual==1){legend_row(x,y,dup_group_color(0),"Same group = same color");y+=22;legend_row(x,y,dup_group_color(1),"Different group");}else{DrawRectangleGradientH(x,y,220,14,(Color){250,202,55,255},(Color){255,45,74,255});y+=22;DrawText("Less                  More",x,y,14,RAYWHITE);}DrawText("Analysis snapshot; F8 for report",x,(int)r.y+252,13,muted);return;}
DrawText(color_mode==0?"Type colors (list/map)":color_mode==1?"Size colors (log scale)":"Age colors (30 days)",x,y,15,muted);y+=22;
if(color_mode==0){
 legend_row(x,y,(Color){68,128,160,255},"Directory");y+=17;
 legend_row(x,y,(Color){101,157,211,255},"Other regular file");y+=17;
 legend_row(x,y,(Color){207,131,91,255},"Image (PNG/JPG)");y+=17;
 legend_row(x,y,(Color){179,104,156,255},"Media (MP3/MP4/MKV)");y+=17;
 legend_row(x,y,(Color){101,188,143,255},"Code (C/PY/RS/JS)");y+=17;
 legend_row(x,y,(Color){178,117,210,255},"Link");y+=17;
 legend_row(x,y,GRAY,"Special file");y+=17;
}else{
 Color a=color_mode==1?(Color){65,150,206,255}:(Color){100,217,155,255};
 Color b=color_mode==1?(Color){245,137,75,255}:(Color){81,105,154,255};
 DrawRectangleGradientH(x,y,220,14,a,b);y+=20;
 DrawText(color_mode==1?"0 B":"Recent",x,y,14,RAYWHITE);
 const char *end=color_mode==1?"100 GB+":"30 days+";
 DrawText(end,x+220-MeasureText(end,14),y,14,RAYWHITE);y+=25;
}
DrawLine(x,y,x+220,y,muted);y+=7;
legend_row(x,y,(Color){255,208,92,255},"Selected");y+=17;
legend_row(x,y,(Color){88,220,150,255},"New / created");y+=17;
legend_row(x,y,(Color){245,184,79,255},"Modified");y+=17;
if(theme_id)DrawText(theme_id==3?"Neon hues = path accents":"Neon hues = styled colors",x,(int)r.y+252,13,muted);
}
static int dup_group_cmp(const void*a,const void*b){
 int i=*(const int*)a,j=*(const int*)b;DupGroup*x=duplicates->groups+i,*y=duplicates->groups+j;
 uint64_t u=dup_sort==0?x->savings:dup_sort==1?(uint64_t)x->count:x->size,v=dup_sort==0?y->savings:dup_sort==1?(uint64_t)y->count:y->size;
 if(u!=v)return u>v?-1:1;return i-j;
}
static void dup_pick_group(int g){
 dup_group=g;dup_member=dup_keeper=-1;dup_mscroll=0;
 if(!duplicates||g<0||g>=duplicates->group_count)return;
 DupGroup*q=duplicates->groups+g;dup_member=duplicates->members[q->first];
 for(int i=0;i<q->count;i++){int id=duplicates->members[q->first+i];if(duplicates->entries[id].flags&DUP_KEEPER)dup_keeper=id;if(duplicates->entries[id].flags&DUP_RECLAIM)dup_member=id;}
 if(dup_keeper<0)dup_keeper=duplicates->members[q->first];
 for(int i=0;i<q->count;i++)if(duplicates->members[q->first+i]==dup_member){dup_mscroll=i>2?i-2:0;break;}
}
static void dup_order_build(void){
 free(dup_order);dup_order=NULL;dup_order_count=dup_gscroll=0;dup_pick_group(-1);
 if(!duplicates||!duplicates->group_count)return;
 dup_order=malloc((size_t)duplicates->group_count*sizeof *dup_order);if(!dup_order)return;
 for(int i=0;i<duplicates->group_count;i++)if(!dup_kind||(dup_kind==1&&duplicates->groups[i].kind==FILE_NODE)||(dup_kind==2&&duplicates->groups[i].kind==F_DIR))dup_order[dup_order_count++]=i;
 qsort(dup_order,(size_t)dup_order_count,sizeof *dup_order,dup_group_cmp);if(dup_order_count)dup_pick_group(dup_order[0]);
}
static void dup_open_panel(void){
 if(captured){EnableCursor();captured=0;}editing=filtering=0;dup_field=0;dup_open=1;
 if(!*dup_roots)snprintf(dup_roots,sizeof dup_roots,"%s",*current?current:home_path());
 if(!*dup_export_path)snprintf(dup_export_path,sizeof dup_export_path,"%s/fsv-duplicates.csv",home_path());
}
static void dup_start_ui(void){
 if(duplicate_job)return;
 duplicate_job=dup_start(dup_roots,dup_cache);dup_action=0;dup_field=0;
 snprintf(dup_status,sizeof dup_status,duplicate_job?"Scanning selected locations; close this panel to continue browsing.":"Could not start duplicate analysis.");
}
static int dup_center_visible(const char*p){
 if(!scene)return 0;
 int match=dup_lookup(duplicates,p);
 for(int i=0;i<count;i++)if(!strcmp(scene->nodes[blocks[i].node].path,p)||(match>=0&&dup_scene_lookup(blocks[i].node)==match)){
  if(captured){EnableCursor();captured=0;}mode=0;walk_elevated=0;selected=blocks[i].node;target_goal=dup_block_center(blocks+i);
  dist_goal=fmaxf(5,fmaxf(blocks[i].h,fmaxf(blocks[i].w,blocks[i].d))*2.f);
  return 1;
 }return 0;
}
static void dup_reveal(int id,int center){
 if(!duplicates||id<0||id>=duplicates->scan->count)return;Node*n=duplicates->scan->nodes+id;
 if(center&&dup_center_visible(n->path)){dup_open=0;return;}
 char path[PATH_CAP];if(strncmp(n->path,"sftp://",7)){if(!explorer_path(duplicates->scan,id,path,sizeof path))return;}else if(n->kind==F_DIR)snprintf(path,sizeof path,"%s",n->path);else if(!parent_path(n->path,path,sizeof path))return;
 if(center||!strncmp(path,"sftp://",7)){
  if(job){snprintf(dup_status,sizeof dup_status,"Wait for the active filesystem scan to finish.");return;}
  if(center)snprintf(dup_focus_path,sizeof dup_focus_path,"%s",n->path);
  dup_open=0;start(path,0,1);
 }else if(!open_directory(path))snprintf(dup_status,sizeof dup_status,"Could not open directory.");
}
static void dup_poll(void){
 if(duplicate_job&&dup_ready(duplicate_job)){
  if(dup_action){int a=dup_action;int ok=dup_action_take(duplicate_job,dup_status,sizeof dup_status);duplicate_job=NULL;dup_action=0;
   if(a!=DUP_EXPORT&&ok){dup_stale=1;msg(dup_status);}}
  else{DupResult*r=dup_take(duplicate_job);duplicate_job=NULL;
   if(r&&!r->canceled&&r->scan&&r->entries){dup_free(duplicates);duplicates=r;dup_stale=0;dup_order_build();char sz[40];size_text(r->savings,sz,sizeof sz);snprintf(dup_status,sizeof dup_status,"%d file groups, %d directory groups; %s logical savings%s",r->file_groups,r->dir_groups,sz,r->partial?" (partial scan)":"");if(*r->error)snprintf(dup_status,sizeof dup_status,"%s",r->error);if(dup_visual||dup_links||dup_isolate)rebuild(0);}
   else{snprintf(dup_status,sizeof dup_status,"%s",r&&r->canceled?"Analysis canceled; previous report retained.":r&&*r->error?r->error:"Analysis failed.");dup_free(r);}
  }msg(dup_status);
 }
 if(*dup_focus_path&&!job){if(!dup_center_visible(dup_focus_path))msg("Location opened; selected entry is outside the visible layout limit.");dup_focus_path[0]=0;}
}
static void dup_field_draw(Rectangle r,char*value,size_t cap,int field){
 DrawRectangleRec(r,dup_field==field?(Color){53,77,91,255}:bg);
 if(ui_press()&&CheckCollisionPointRec(GetMousePosition(),r))dup_field=field;
 if(dup_field==field&&!ui_locked){input_text(value,cap);if(IsKeyPressed(KEY_ENTER))dup_field=0;}
 const char*p=value;while(*p&&MeasureText(p,15)>r.width-14){p++;while(*p&&((unsigned char)*p&0xc0)==0x80)p++;}
 label_fit(p,(int)r.x+7,(int)r.y+7,(int)r.width-14,15,RAYWHITE);
}
static const char*dup_stage_name(int s){switch(s){case DUP_ENUM:return "Enumerating directories";case DUP_METADATA:return "Reading file identity";case DUP_SAMPLE:return "Sampling candidate files";case DUP_HASH:return "Hashing candidates";case DUP_VERIFY:return "Verifying exact bytes";case DUP_DIRECTORIES:return "Matching directory trees";case DUP_ACTION:return "Running requested action";default:return "Starting";}}
static void dup_date(const Node*v,char*out,size_t n){
 uint64_t stamp=v->mtime;
#ifdef _WIN32
 if(strncmp(v->path,"sftp://",7)){if(stamp<UINT64_C(116444736000000000)){snprintf(out,n,"Unknown date");return;}stamp=(stamp-UINT64_C(116444736000000000))/UINT64_C(10000000);}
#endif
 time_t t=(time_t)stamp;struct tm *tm=localtime(&t);if(!tm||!strftime(out,n,"%Y-%m-%d %H:%M",tm))snprintf(out,n,"Unknown date");
}
static void duplicate_panel(int w,int h){
 Rectangle r={SIDE+8,BAR+10,(float)w-SIDE-16,(float)h-BAR-46};int x=(int)r.x+10,y=(int)r.y,W=(int)r.width-20;
 DrawRectangle(0,0,w,h,(Color){0,0,0,175});DrawRectangleRec(r,panel);
 DrawText("Duplicate files and storage analysis",x,y+12,22,accent);
 if(button((Rectangle){r.x+r.width-78,r.y+7,68,28},"Close",0)||IsKeyPressed(KEY_ESCAPE)){dup_open=dup_confirm=dup_field=0;return;}
 if(dup_confirm){
  DrawText(dup_confirm==DUP_REMOVE?"Permanently remove one duplicate?":"Share identical extents (Linux)?",x,y+60,19,dup_confirm==DUP_REMOVE?ORANGE:accent);
  DrawText("Keep this file:",x,y+100,16,muted);label_fit(duplicates->scan->nodes[dup_keeper].path,x,y+122,W,16,RAYWHITE);
  DrawText("Selected duplicate:",x,y+155,16,muted);label_fit(duplicates->scan->nodes[dup_member].path,x,y+178,W,16,RAYWHITE);
  DrawText(dup_confirm==DUP_REMOVE?"Permanent deletion, not the trash. Back up important files first.":"Kernel verifies identical bytes; filenames and metadata stay intact.",x,y+220,15,RAYWHITE);
  DrawText("Both files will be rechecked against the report before proceeding.",x,y+247,15,muted);
  DrawText("Do not use cleanup in directories being modified by other users.",x,y+271,15,muted);
  if(button((Rectangle){x,y+312,145,34},"Confirm action",0)&&!duplicate_job){duplicate_job=dup_action_start(duplicates,dup_keeper,dup_member,dup_confirm);dup_action=duplicate_job?dup_confirm:0;dup_confirm=0;snprintf(dup_status,sizeof dup_status,duplicate_job?"Rechecking both files in background...":"Action refused: requires distinct, eligible local files.");}
  if(button((Rectangle){x+155,y+312,100,34},"Back",0))dup_confirm=0;return;
 }
 dup_field_draw((Rectangle){x,y+43,W,29},dup_roots,sizeof dup_roots,1);
 if(button((Rectangle){x,y+77,102,28},"Use current",0)&&!duplicate_job){snprintf(dup_roots,sizeof dup_roots,"%s",*current?current:home_path());dup_field=0;}
 if(button((Rectangle){x+106,y+77,92,28},"Analyze",0)&&!duplicate_job)dup_start_ui();
 if(button((Rectangle){x+202,y+77,102,28},dup_cache?"Cache on":"Cache off",dup_cache)&&!duplicate_job)dup_cache=!dup_cache;
 if(duplicate_job&&dup_action!=DUP_EXPORT&&button((Rectangle){x+308,y+77,80,28},"Cancel",0))dup_cancel(duplicate_job);
 label_fit("Enter mounted disk root or multiple roots separated by ' | '. SFTP reads file contents.",x,y+109,W,14,muted);
 if(duplicate_job){DupProgress p;dup_progress(duplicate_job,&p);label_fit(TextFormat("%s%s: %d / %d, %d entries",p.canceling?"Canceling - ":"",dup_stage_name(p.stage),p.done,p.total,p.scanned),x,y+129,W,15,accent);if(p.total>0)DrawRectangle(x,y+148,(int)(W*Clamp((float)p.done/p.total,0,1)),3,accent);}
 else label_fit(*dup_status?dup_status:"Read-only scan until a cleanup action is explicitly confirmed.",x,y+129,W,15,accent);
 int foot=(int)(r.y+r.height)-150,top=y+179,listw=(int)(W*.42f),right=x+listw+8,memberw=W-listw-8;
 const char*sorts[]={"Savings","Copies","Size"};const char*kinds[]={"All groups","Files","Directories"};
 if(button((Rectangle){x,y+151,100,25},sorts[dup_sort],0)){dup_sort=(dup_sort+1)%3;dup_order_build();}
 if(button((Rectangle){x+104,y+151,110,25},kinds[dup_kind],0)){dup_kind=(dup_kind+1)%3;dup_order_build();}
 if(duplicates){char sz[40];size_text(duplicates->savings,sz,sizeof sz);label_fit(TextFormat("%s savings / %d cached%s",sz,duplicates->cache_hits,dup_stale?" / STALE":""),x+218,y+156,W-218,14,muted);}
 int rows=(foot-top)/23;if(rows<1)rows=1;
 Rectangle left={x,top,listw,rows*23.f},rightrect={right,top,memberw,rows*23.f};DrawRectangleRec(left,bg);DrawRectangleRec(rightrect,bg);
 Vector2 mouse=GetMousePosition();int wheel=(int)GetMouseWheelMove();
 if(CheckCollisionPointRec(mouse,left))dup_gscroll-=wheel*3;
 int maxscroll=dup_order_count>rows?dup_order_count-rows:0;dup_gscroll=(int)Clamp(dup_gscroll,0,maxscroll);
 for(int i=0;i<rows&&dup_gscroll+i<dup_order_count;i++){int g=dup_order[dup_gscroll+i];DupGroup*q=duplicates->groups+g;Rectangle rr={x,top+i*23,listw,23};
  if(g==dup_group||CheckCollisionPointRec(mouse,rr))DrawRectangleRec(rr,(Color){45,76,94,255});
  DrawRectangle(x+4,top+i*23+5,12,12,dup_group_color(g));char sz[40];size_text(dup_sort==2?q->size:q->savings,sz,sizeof sz);
  label_fit(TextFormat("%s %d | %d copies | %s",q->kind==F_DIR?"DIR":"FILE",g+1,q->count,sz),x+21,top+i*23+4,listw-25,14,RAYWHITE);
  if(ui_press()&&CheckCollisionPointRec(mouse,rr)){dup_pick_group(g);dup_field=0;}
 }
 if(duplicates&&dup_group>=0){DupGroup*q=duplicates->groups+dup_group;
  if(CheckCollisionPointRec(mouse,rightrect))dup_mscroll-=wheel*3;
  dup_mscroll=(int)Clamp(dup_mscroll,0,q->count>rows?q->count-rows:0);
  for(int i=0;i<rows&&dup_mscroll+i<q->count;i++){int id=duplicates->members[q->first+dup_mscroll+i];Node*v=duplicates->scan->nodes+id;unsigned f=duplicates->entries[id].flags;
   Rectangle rr={right,top+i*23,memberw,23};if(id==dup_member||CheckCollisionPointRec(mouse,rr))DrawRectangleRec(rr,(Color){45,76,94,255});
   char date[40];dup_date(v,date,sizeof date);label_fit(TextFormat("%s%s%s  %s  %s",id==dup_keeper?"KEEP ":"",f&DUP_HARDLINK?"LINK ":"",f&DUP_REMOTE?"SSH ":"",date,v->path),right+5,top+i*23+4,memberw-10,14,RAYWHITE);
   if(ui_press()&&CheckCollisionPointRec(mouse,rr)){dup_field=0;if(id==dup_member&&last_click_region==3&&GetTime()-last_click<.4)dup_reveal(id,0);dup_member=id;last_click_region=3;last_click=GetTime();}
  }
 }
 if(duplicates&&dup_member>=0)label_fit(duplicates->scan->nodes[dup_member].path,x,foot+3,W,15,RAYWHITE);
 int by=foot+25;
 if(button((Rectangle){x,by,70,26},"Reveal",0)&&dup_member>=0)dup_reveal(dup_member,0);
 if(button((Rectangle){x+74,by,70,26},"Center",0)&&dup_member>=0)dup_reveal(dup_member,1);
 if(button((Rectangle){x+148,by,80,26},"Copy path",0)&&dup_member>=0)SetClipboardText(duplicates->scan->nodes[dup_member].path);
 if(button((Rectangle){x+232,by,110,26},"Keep selected",0)&&dup_member>=0&&!duplicate_job)dup_keeper=dup_member;
 int can=duplicates&&!dup_stale&&!duplicate_job&&dup_group>=0&&duplicates->groups[dup_group].kind==FILE_NODE&&dup_keeper>=0&&dup_member>=0&&dup_keeper!=dup_member&&!(duplicates->entries[dup_keeper].flags&DUP_REMOTE)&&!(duplicates->entries[dup_member].flags&(DUP_REMOTE|DUP_HARDLINK));
 if(can&&button((Rectangle){x+346,by,86,26},"Remove",0))dup_confirm=DUP_REMOVE;
#ifdef __linux__
 if(can&&button((Rectangle){x+436,by,115,26},"Share extents",0))dup_confirm=DUP_SHARE_EXTENTS;
#endif
 by+=30;
 if(button((Rectangle){x,by,100,26},"Group colors",dup_visual==1)&&duplicates){dup_visual=dup_visual==1?0:1;rebuild(0);}
 if(button((Rectangle){x+104,by,88,26},"Links",dup_links)&&duplicates){dup_links=!dup_links;rebuild(0);}
 if(button((Rectangle){x+196,by,96,26},"Isolate",dup_isolate)&&duplicates){dup_isolate=!dup_isolate;rebuild(0);}
 if(button((Rectangle){x+296,by,100,26},"Waste",dup_visual==2)&&duplicates){dup_visual=dup_visual==2?0:2;rebuild(0);}
 if(button((Rectangle){x+400,by,86,26},"Reset view",0)){dup_visual=dup_links=dup_isolate=0;rebuild(0);}
 by+=30;dup_field_draw((Rectangle){x,by,W-124,26},dup_export_path,sizeof dup_export_path,2);
 if(button((Rectangle){x+W-120,by,58,26},"CSV",0)&&duplicates&&!duplicate_job){duplicate_job=dup_export_start(duplicates,dup_export_path,0);dup_action=duplicate_job?DUP_EXPORT:0;}
 if(button((Rectangle){x+W-58,by,58,26},"JSON",0)&&duplicates&&!duplicate_job){duplicate_job=dup_export_start(duplicates,dup_export_path,1);dup_action=duplicate_job?DUP_EXPORT:0;}
 label_fit("Snapshot only. Savings exclude hard-link aliases and remote files; actual freed space varies.",x,by+31,W,13,muted);
}
static void ui(int w,int h){
DrawRectangle(0,0,w,BAR,panel);DrawRectangle(0,BAR,SIDE,h-BAR,panel);DrawText("FSV-NG  0.8.5",12,8,22,accent);
if(button((Rectangle){181,6,60,29},"Files",manage))manage=!manage;
if(button((Rectangle){245,6,54,29},"MapV",tree==LAYOUT_MAP)){tree=LAYOUT_MAP;rebuild(1);}
if(button((Rectangle){303,6,54,29},"TreeV",tree==LAYOUT_TREE)){tree=LAYOUT_TREE;rebuild(1);}
if(button((Rectangle){361,6,61,29},"Radial",tree==LAYOUT_RADIAL)){tree=LAYOUT_RADIAL;rebuild(1);}
if(button((Rectangle){426,6,83,29},"Topology",tree==LAYOUT_TOPOLOGY)){tree=LAYOUT_TOPOLOGY;rebuild(1);}
if(button((Rectangle){513,6,93,29},"Orbit / Fly",!mode))switch_mode(0);if(button((Rectangle){610,6,52,29},"Walk",mode==1))switch_mode(1);
if(button((Rectangle){666,6,67,29},"Refresh",0))start(current,1,0);
if(button((Rectangle){737,6,47,29},"Live",live)){live=!live;if(!live)watch_due=0;else if(*current&&!job)start(current,1,0);}
if(button((Rectangle){788,6,70,29},uniform?"Uniform":"Size height",uniform)){uniform=!uniform;rebuild(0);}
if(button((Rectangle){862,6,22,29},"-",0)&&depth>1&&tree!=LAYOUT_TOPOLOGY){depth--;rebuild(0);}
DrawText(tree==LAYOUT_TOPOLOGY?"All":TextFormat("D%d",depth),887,13,15,muted);
if(button((Rectangle){910,6,24,29},"+",0)&&depth<5&&tree!=LAYOUT_TOPOLOGY){depth++;rebuild(0);}
if(button((Rectangle){938,6,(float)w-946,29},w>=1100?TextFormat("Theme: %s",theme_names[theme_id]):"Theme",theme_id!=0))set_theme((theme_id+1)%4,1);
if(button((Rectangle){8,42,55,34},"Back",0)&&hist&&!job){hist--;start(history[hist],0,0);}if(button((Rectangle){67,42,44,34},"Up",0)){char p[PATH_CAP];if(parent_path(current,p,sizeof p))start(p,0,1);}Rectangle r={115,42,(float)w-190,34};
static double caret_epoch;static int caret_focused;
DrawRectangleRec(r,editing?(Color){53,77,91,255}:bg);
if(CheckCollisionPointRec(GetMousePosition(),r)&&ui_press()){editing=1;filtering=0;caret_epoch=GetTime();}
else if(ui_press())editing=0;
if(editing&&!ui_locked){
    char before[PATH_CAP];snprintf(before,sizeof before,"%s",location);
    input_text(location,sizeof location);
    if(strcmp(before,location))caret_epoch=GetTime();
    if(IsKeyPressed(KEY_ENTER)){editing=0;start(location,0,1);}
    if(IsKeyPressed(KEY_ESCAPE))editing=0;
}
int focused=editing&&!ui_locked&&IsWindowFocused();
if(focused&&!caret_focused)caret_epoch=GetTime();
caret_focused=focused;
/* Leave space for the insertion caret, including in a long UTF-8 path. */
const char*shown=location;int available=(int)r.width-16;
while(*shown&&MeasureText(shown,16)>available){shown++;while(*shown&&((unsigned char)*shown&0xc0)==0x80)shown++;}
label_fit(shown,121,52,available,16,RAYWHITE);
if(focused&&fmod(GetTime()-caret_epoch,1.0)<.5){
    int x=121+MeasureText(shown,16)+2;
    DrawRectangle(x,49,2,20,RAYWHITE);
}
if(button((Rectangle){w-70,42,62,34},"Go",0)){editing=0;start(location,0,1);}

if(button((Rectangle){8,82,60,30},"Fit",0))fit();
if(button((Rectangle){72,82,65,30},"Home",0))start(home_path(),0,1);
if(button((Rectangle){141,82,70,30},"Signs",show_signs)){show_signs=!show_signs;renderer_signs(show_signs);}
if(button((Rectangle){215,82,64,30},"Grid",show_grid))show_grid=!show_grid;
if(button((Rectangle){283,82,83,30},"Minimap",show_map))show_map=!show_map;
const char *sh[]={"Shadow off","Shadow low","Shadow high","Shadow ultra"};
if(button((Rectangle){370,82,108,30},sh[shadow_level],shadow_level)){shadow_level=(shadow_level+1)%4;int q[]={0,1024,2048,4096};renderer_shadows(q[shadow_level]);}
const char *colors[]={"Color: type","Color: size","Color: age"};
if(button((Rectangle){482,82,102,30},colors[color_mode],0)){color_mode=(color_mode+1)%3;rebuild(0);}
if(button((Rectangle){588,82,92,30},"Activity",show_activity)){show_activity=!show_activity;if(show_activity)show_legend=0;}
if(button((Rectangle){684,82,120,30},"Connect SFTP",0)){snprintf(location,sizeof location,"sftp://user@host/path");editing=1;filtering=0;}if(button((Rectangle){808,82,100,30},TextFormat("Limit: %dK",scan_limit/1000),0)){scan_limit=scan_limit==50000?100000:scan_limit==100000?250000:50000;if(*current)start(current,1,0);}
const char *qnames[]={"Auto","High","Balanced","Fast"};if(button((Rectangle){912,82,(float)w-920,30},w>=1150?TextFormat("Graphics: %s",qnames[quality_mode]):qnames[quality_mode],quality_mode!=0)){quality_mode=(quality_mode+1)%4;slow_frames=fast_frames=0;viewport_dirty=1;}
DrawText("DIRECTORY",12,BAR+8,16,muted);if(button((Rectangle){113,BAR+3,55,24},"View A",slot_active==0)&&slot_active!=0&&!job){slot_active=0;if(*slots[0])start(slots[0],0,0);else start(home_path(),0,0);}if(button((Rectangle){172,BAR+3,55,24},"View B",slot_active==1)&&slot_active!=1&&!job){slot_active=1;if(*slots[1])start(slots[1],0,0);else start(home_path(),0,0);}if(button((Rectangle){238,BAR+3,102,24},"File actions",manage))manage=1;Rectangle fr={10,BAR+30,SIDE-20,28};DrawRectangleRec(fr,filtering?(Color){53,77,91,255}:bg);if(ui_press()){filtering=CheckCollisionPointRec(GetMousePosition(),fr);if(filtering)editing=0;}if(filtering&&!ui_locked){input_text(filter,sizeof filter);scroll=0;if(IsKeyPressed(KEY_ESCAPE)||IsKeyPressed(KEY_ENTER))filtering=0;}label_fit(*filter?filter:"Filter filenames...",16,BAR+36,SIDE-32,15,*filter?RAYWHITE:muted);
int top=BAR+93,bottom=h-180,rows=(bottom-top)/26;if(rows<1)rows=1;Vector2 mouse=GetMousePosition();if(!ui_locked&&mouse.x<SIDE&&mouse.y>=top&&mouse.y<bottom)scroll=(int)fmaxf(0,scroll-GetMouseWheelMove()*3);
if(button((Rectangle){10,BAR+61,142,27},sort_mode==0?"Name (sorted)":"Name",sort_mode==0)){if(sort_mode==0)sort_desc=!sort_desc;else{sort_mode=0;sort_desc=0;}sort_rows();scroll=0;}if(button((Rectangle){156,BAR+61,85,27},"Size",sort_mode==1)){if(sort_mode==1)sort_desc=!sort_desc;else{sort_mode=1;sort_desc=1;}sort_rows();scroll=0;}if(button((Rectangle){245,BAR+61,95,27},"Modified",sort_mode==2)){if(sort_mode==2)sort_desc=!sort_desc;else{sort_mode=2;sort_desc=1;}sort_rows();scroll=0;}
if(scene&&scene->count){int index=0,drawn=0;for(int ri=0;ri<rows_count;ri++){int i=rows_list[ri];Node*n=&scene->nodes[i];if(*filter&&!strstr(n->name,filter))continue;if(index++<scroll)continue;if(drawn>=rows)break;int y=top+26*drawn++;Rectangle rr={8,y,SIDE-16,25};int hover=CheckCollisionPointRec(mouse,rr);if(i==selected||hover)DrawRectangleRec(rr,i==selected?(Color){52,91,115,255}:(Color){39,56,71,255});char size[32];size_text(n->size,size,sizeof size);DrawText(n->kind==F_DIR?"D":n->kind==LINK?"L":"F",13,y+3,15,node_color(i));label_fit(n->name,31,y+4,SIDE-142,16,RAYWHITE);DrawText(size,SIDE-14-MeasureText(size,15),y+4,15,muted);if(hover&&ui_press()){selected=i;close_preview();if(i==last_clicked&&last_click_region==2&&GetTime()-last_click<.4){reveal_node();last_clicked=-1;}else last_clicked=i;last_click_region=2;last_click=GetTime();}}if(index<=scroll&&scroll)scroll=0;}
DrawLine(8,bottom,SIDE-8,bottom,muted);if(scene&&selected>=0&&selected<scene->count){Node*n=&scene->nodes[selected];char sz[40];size_text(n->size,sz,sizeof sz);label_fit(n->name,12,bottom+9,SIDE-24,18,RAYWHITE);DrawText(TextFormat("%s%s  |  %s",n->partial?">= ":"",sz,n->kind==F_DIR?"Directory":n->kind==FILE_NODE?"File":n->kind==LINK?"Link":"Special"),12,bottom+32,16,muted);label_fit(n->path,12,bottom+51,SIDE-24,14,muted);if(button((Rectangle){10,bottom+74,158,31},n->kind==F_DIR?"Enter directory":"Preview file",0))enter_node();if((n->kind==FILE_NODE||n->kind==F_DIR)&&strncmp(n->path,"sftp://",7)&&button((Rectangle){172,bottom+74,168,31},"Show in file manager",0))reveal_node();}
DrawText("V mode / F fit / L mouse-look / T theme",10,h-58,14,muted);DrawText("WASD / Space,Q height / E inspect",10,h-39,14,muted);
DrawRectangle(0,h-26,w,26,(Color){17,25,36,255});label_fit(notice,12,h-21,w-24,14,muted);
DrawText(TextFormat("%s  |  %d FPS  |  %d%%  |  P: graphics",theme_names[theme_id],GetFPS(),quality_level()==0?100:quality_level()==1?75:50),SIDE+12,h-51,15,accent);if(tree==LAYOUT_TOPOLOGY&&scene)DrawText(TextFormat("Topology: %d / %d scanned entries%s",count,scene->count,count<scene->count?" (display capped)":""),SIDE+12,BAR+35,15,accent);
if(button((Rectangle){SIDE+12,h-85,28,28},"-",0))speed_level=nav_speed_step(speed_level,-1);
if(button((Rectangle){SIDE+43,h-85,142,28},TextFormat("Speed: %gx",nav_speed_multiplier(speed_level)),0))speed_level=(speed_level+1)%NAV_SPEED_COUNT;
if(button((Rectangle){SIDE+188,h-85,28,28},"+",0))speed_level=nav_speed_step(speed_level,1);
if(button((Rectangle){SIDE+223,h-85,100,28},"Legend (K)",show_legend)){show_legend=!show_legend;if(show_legend)show_activity=0;}
if(button((Rectangle){SIDE+327,h-85,117,28},duplicate_job?"Analyzing...":"Duplicates",dup_visual||dup_links||dup_isolate))dup_open_panel();
if(show_map){
 if(!map_cache.id){map_cache=LoadRenderTexture(175,175);map_cached=0;}
 if(map_cache.id){
  if(map_cached!=map_generation){BeginTextureMode(map_cache);ClearBackground((Color){14,22,33,255});if(tree==LAYOUT_TOPOLOGY){for(int i=1;i<count;i++){int j=parent_block[i];if(j<0)continue;Vector2 a=map_point(blocks[i].x,blocks[i].z),b=map_point(blocks[j].x,blocks[j].z);a.x-=minimap.x;a.y-=minimap.y;b.x-=minimap.x;b.y-=minimap.y;DrawLineV(a,b,accent);}}for(int i=0;i<count;i++){Block*b=&blocks[i];Vector2 p=map_point(b->x,b->z);float k=(minimap.width-12)/scene_span;if(b->segments){Color col=base_color(b->node);for(int s=0;s<b->segments;s++){PolarPoint q[4];radial_quad(b,s,q);Vector2 a[4];for(int j=0;j<4;j++){a[j]=map_point(q[j].x,q[j].z);a[j].x-=minimap.x;a[j].y-=minimap.y;}DrawTriangle(a[0],a[2],a[1],col);DrawTriangle(a[0],a[3],a[2],col);}}else DrawRectangle((int)(p.x-minimap.x-b->w*k/2),(int)(p.y-minimap.y-b->d*k/2),(int)fmaxf(1,b->w*k),(int)fmaxf(1,b->d*k),base_color(b->node));}EndTextureMode();map_cached=map_generation;}
  DrawTextureRec(map_cache.texture,(Rectangle){0,0,175,-175},(Vector2){minimap.x,minimap.y},WHITE);
 }else DrawRectangleRec(minimap,(Color){14,22,33,230});
 DrawRectangleLinesEx(minimap,1,muted);Vector2 p=map_point(camera.position.x,camera.position.z);p.x=Clamp(p.x,minimap.x+3,minimap.x+minimap.width-3);p.y=Clamp(p.y,minimap.y+3,minimap.y+minimap.height-3);DrawCircleV(p,4,YELLOW);
}

if(show_legend)draw_legend(w);
if(show_activity){int ay=h-28-((activity_count+2)*22);int ax=w-360;DrawRectangle(ax,ay,350,h-28-ay,(Color){18,29,42,245});DrawText("Filesystem activity",ax+10,ay+8,17,accent);for(int z=0;z<activity_count;z++)label_fit(activity[z],ax+10,ay+32+22*z,330,14,RAYWHITE);}
if(mode){int cx=SIDE+vw/2,cy=BAR+vh/2;DrawLine(cx-8,cy,cx+8,cy,RAYWHITE);DrawLine(cx,cy-8,cx,cy+8,RAYWHITE);DrawText(TextFormat("WALK%s  |  y %.1f",walk_elevated?" / ELEVATED":"",eye.y),SIDE+12,BAR+12,18,RAYWHITE);}
}
static void modal(int w,int h){if(dup_open){duplicate_panel(w,h);return;}if(!preview&&!confirm_open&&!manage&&!manage_confirm&&!show_profiles)return;DrawRectangle(0,0,w,h,(Color){0,0,0,170});Rectangle r={SIDE+20,BAR+20,(float)w-SIDE-40,(float)h-BAR-60};DrawRectangleRec(r,panel);if(button((Rectangle){r.x+r.width-90,r.y+10,78,30},"Close",0)||IsKeyPressed(KEY_ESCAPE)){close_preview();confirm_open=0;manage=manage_confirm=show_profiles=0;return;}
if(show_profiles){DrawText("Saved LAN locations",r.x+15,r.y+15,22,accent);DrawText("Only host, user and directory are stored. No credentials.",r.x+15,r.y+55,16,muted);if(!profile_count)DrawText("No saved locations yet.",r.x+15,r.y+95,16,muted);for(int k=0;k<profile_count;k++){Rectangle q={r.x+15,r.y+88+32*k,r.width-30,29};DrawRectangleRec(q,bg);label_fit(profiles[k],q.x+8,q.y+6,q.width-16,15,RAYWHITE);if(!ui_locked&&CheckCollisionPointRec(GetMousePosition(),q)&&IsMouseButtonPressed(MOUSE_BUTTON_LEFT)&&!job){start(profiles[k],0,1);show_profiles=manage=0;break;}}return;}
if(manage_confirm){const char *name=op_choice==OP_COPY?"Copy file":op_choice==OP_RENAME?"Rename / move":op_choice==OP_DELETE?"Permanently delete":op_choice==OP_CREATE?"Create empty file":"Create directory";DrawText(name,r.x+15,r.y+15,21,op_choice==OP_DELETE?(Color){255,129,129,255}:accent);
char *edit=(op_choice==OP_MKDIR||op_choice==OP_CREATE)?op_src:op_dst;int has_input=op_choice!=OP_DELETE;
DrawText(op_choice==OP_CREATE||op_choice==OP_MKDIR?"Enter the complete new path:":"Source:",r.x+15,r.y+58,17,muted);
if(op_choice!=OP_MKDIR&&op_choice!=OP_CREATE)label_fit(op_src,(int)r.x+15,(int)r.y+86,(int)r.width-30,16,RAYWHITE);
if(has_input){if(op_choice==OP_COPY||op_choice==OP_RENAME)DrawText("Destination (complete local path or SFTP URL):",r.x+15,r.y+117,16,muted);
int y=(int)r.y+145;DrawRectangle((int)r.x+15,y,(int)r.width-30,38,bg);input_text(edit,PATH_CAP);const char *p=edit;while(*p&&MeasureText(p,16)>r.width-45){p++;while(*p&&((unsigned char)*p&0xc0)==0x80)p++;}label_fit(p,(int)r.x+22,y+10,(int)r.width-44,16,RAYWHITE);}
const char *warning=op_choice==OP_DELETE?"Permanent removal. Only a regular file or empty directory; no undo.":op_choice==OP_COPY?"No overwrite. A failed transfer may leave an incomplete new file.":op_choice==OP_RENAME?"No overwrite. Same filesystem or SSH account only.":"No overwrite. Uses your current account permissions.";
label_fit(warning,(int)r.x+15,(int)r.y+203,(int)r.width-30,15,muted);
if(button((Rectangle){r.x+15,r.y+239,165,36},op_choice==OP_DELETE?"Delete permanently":"Confirm operation",0)){op_job=fileop_start(op_choice,op_src,op_dst,op_kind);manage=manage_confirm=0;if(op_job)msg("File operation in progress...");else msg("Could not start operation.");}if(button((Rectangle){r.x+190,r.y+239,100,36},"Cancel",0))manage_confirm=0;return;}
if(manage){DrawText("File management",r.x+15,r.y+15,22,accent);DrawText("Operations are explicit and use your account permissions.",r.x+15,r.y+60,16,muted);
if(button((Rectangle){r.x+15,r.y+100,152,34},"New folder",0))choose_operation(OP_MKDIR);
if(button((Rectangle){r.x+175,r.y+100,152,34},"New empty file",0))choose_operation(OP_CREATE);
if(button((Rectangle){r.x+15,r.y+143,152,34},"Copy selected",0))choose_operation(OP_COPY);
if(button((Rectangle){r.x+175,r.y+143,152,34},"Rename / move",0))choose_operation(OP_RENAME);
if(button((Rectangle){r.x+15,r.y+186,152,34},"Delete selected",0))choose_operation(OP_DELETE);
if(button((Rectangle){r.x+175,r.y+186,152,34},"Copy to clipboard",0)&&selected>0&&scene&&scene->nodes[selected].kind==FILE_NODE){snprintf(copy_path,sizeof copy_path,"%s",scene->nodes[selected].path);SetClipboardText(copy_path);msg("File source saved. Navigate to another location and use Paste file.");manage=0;}
if(button((Rectangle){r.x+15,r.y+229,152,34},"Paste file",0)&&*copy_path&&*current&&!op_job){const char*name=strrchr(copy_path,'/'),*b=strrchr(copy_path,'\\');if(!name||(b&&b>name))name=b;name=name?name+1:copy_path;op_choice=OP_COPY;op_kind=FILE_NODE;snprintf(op_src,sizeof op_src,"%s",copy_path);if(make_path(op_dst,current,name))manage_confirm=1;}
if(button((Rectangle){r.x+175,r.y+229,152,34},animate?"Animation on":"Animation off",animate))animate=!animate;
label_fit(*copy_path?copy_path:"No copied file",r.x+15,r.y+282,r.width-30,15,muted);if(button((Rectangle){r.x+15,r.y+310,152,34},"Save LAN location",0)){profile_save(current,notice,sizeof notice);profile_count=profiles_load(profiles);}if(button((Rectangle){r.x+175,r.y+310,152,34},"Saved locations",0)){profile_count=profiles_load(profiles);show_profiles=1;manage=0;}if(button((Rectangle){r.x+15,r.y+353,152,34},"Open file externally",0)&&scene&&selected>=0&&selected<scene->count&&scene->nodes[selected].kind==FILE_NODE&&strncmp(scene->nodes[selected].path,"sftp://",7)){snprintf(open_path,sizeof open_path,"%s",scene->nodes[selected].path);manage=0;confirm_open=1;}return;}
if(media_confirm){DrawText("Remote media preview",r.x+15,r.y+15,20,accent);label_fit(media_path,r.x+15,r.y+65,r.width-30,16,RAYWHITE);DrawText("Download up to 64 MiB into memory for playback?",r.x+15,r.y+105,16,muted);if(button((Rectangle){r.x+15,r.y+145,170,34},"Download and play",0))preview_media_start();return;}
if(media_active()){DrawText("Media preview",r.x+15,r.y+15,20,accent);Texture2D t=media_texture();if(t.id){float k=fminf((r.width-28)/t.width,(r.height-145)/t.height),dw=k*t.width,dh=k*t.height;DrawTexturePro(t,(Rectangle){0,0,t.width,t.height},(Rectangle){r.x+(r.width-dw)/2,r.y+52+(r.height-145-dh)/2,dw,dh},(Vector2){0,0},0,WHITE);}else DrawText("Audio playback",r.x+20,r.y+80,24,RAYWHITE);
float total=media_duration(),pos=media_position();int y=(int)(r.y+r.height-72);Rectangle slider={r.x+110,y+8,r.width-130,14};DrawRectangleRec(slider,bg);if(total>0)DrawRectangleRec((Rectangle){slider.x,slider.y,slider.width*Clamp(pos/total,0,1),slider.height},accent);
if(total>0&&CheckCollisionPointRec(GetMousePosition(),slider)&&IsMouseButtonPressed(MOUSE_BUTTON_LEFT))media_seek(Clamp((GetMouseX()-slider.x)/slider.width,0,1));
if(button((Rectangle){r.x+15,y,82,31},media_playing()?"Pause":"Play",0))media_toggle();DrawText(TextFormat("%.1f / %.1f s",pos,total),r.x+110,y+27,15,muted);return;}
if(confirm_open){DrawText("Open this file in the system's default application?",r.x+15,r.y+65,18,RAYWHITE);label_fit(open_path,(int)r.x+15,(int)r.y+92,(int)r.width-30,15,muted);DrawText("Only open files you trust.",r.x+15,r.y+112,15,muted);if(button((Rectangle){r.x+15,r.y+130,110,32},"Open file",0)){if(!open_local(open_path))msg("Could not open file.");confirm_open=0;}return;}
if(image_tex.id){DrawText(TextFormat("Image preview  |  %d × %d",image_tex.width,image_tex.height),r.x+12,r.y+15,18,RAYWHITE);image_zoom=Clamp(image_zoom*expf(GetMouseWheelMove()*.15f),.25f,6);float k=fminf((r.width-28)/image_tex.width,(r.height-75)/image_tex.height)*image_zoom;float dw=image_tex.width*k,dh=image_tex.height*k;BeginScissorMode((int)r.x+12,(int)r.y+52,(int)r.width-24,(int)r.height-64);DrawTexturePro(image_tex,(Rectangle){0,0,(float)image_tex.width,(float)image_tex.height},(Rectangle){r.x+(r.width-dw)/2,r.y+52+(r.height-64-dh)/2,dw,dh},(Vector2){0,0},0,WHITE);EndScissorMode();return;}
DrawText("Read-only preview",r.x+12,r.y+15,18,RAYWHITE);preview_scroll=(int)fmaxf(0,preview_scroll-GetMouseWheelMove()*3);int y=(int)r.y+54,skip=preview_scroll;const char*p=text;while(*p&&y<r.y+r.height-24){const char*e=strchr(p,'\n');size_t n=e?(size_t)(e-p):strlen(p);if(skip)skip--;else{char line[1024];if(n>=sizeof line)n=sizeof line-1;memcpy(line,p,n);line[n]=0;label_fit(line,(int)r.x+12,y,(int)r.width-24,15,RAYWHITE);y+=20;}if(!e)break;p=e+1;}}
static int video_smoke(const char*p){if(!init_core())return 1;InitWindow(480,320,"FSV video smoke");if(!IsWindowReady()){close_core();return 2;}SetTargetFPS(60);Job*j=media_start(p);char e[256]="";int n=0;unsigned char*d=j?media_take(j,&n,e,sizeof e):NULL;int ok=d&&media_open(d,n,p,e,sizeof e);if(ok){for(int i=0;i<360&&!WindowShouldClose();i++){media_tick();BeginDrawing();ClearBackground(BLACK);Texture2D t=media_texture();if(t.id)DrawTexturePro(t,(Rectangle){0,0,t.width,t.height},(Rectangle){0,0,480,320},(Vector2){0,0},0,WHITE);EndDrawing();if(media_frame_ready()){ok=1;break;}ok=0;}}if(!ok)fprintf(stderr,"Video smoke failed: %s\n",e);media_shutdown();CloseWindow();close_core();return ok?0:3;}
static int duplicate_cli(int argc,char**argv){
 if(argc<3){fprintf(stderr,"Usage: fsv-ng --duplicates ROOT [--no-cache] [--csv PATH | --json PATH]\n");return 2;}
 const char*path=NULL;int json=0,cache=1;
 for(int i=3;i<argc;i++){if(!strcmp(argv[i],"--no-cache"))cache=0;else if((!strcmp(argv[i],"--csv")||!strcmp(argv[i],"--json"))&&i+1<argc){json=!strcmp(argv[i],"--json");path=argv[++i];}else return 2;}
 if(!init_core())return 1;DupJob*j=dup_start(argv[2],cache);DupResult*r=j?dup_take(j):NULL;if(!r){close_core();return 1;}
 int rc=r->partial?3:0;fprintf(stderr,"%d files; %d file groups; %d directory groups; %llu redundant logical bytes; %d cached%s\n",r->files,r->file_groups,r->dir_groups,(unsigned long long)r->savings,r->cache_hits,r->partial?" (partial)":"");
 if(*r->error)fprintf(stderr,"%s\n",r->error);
 if(path){char err[256];if(!dup_export(r,path,json,err,sizeof err)){fprintf(stderr,"%s\n",err);rc=2;}}else for(int g=0;g<r->group_count;g++){DupGroup*q=r->groups+g;printf("%s group %d: %d copies, %llu bytes, %llu logical savings\n",q->kind==F_DIR?"directory":"file",g+1,q->count,(unsigned long long)q->size,(unsigned long long)q->savings);for(int i=0;i<q->count;i++)printf("  %s\n",r->scan->nodes[r->members[q->first+i]].path);}
 dup_free(r);close_core();return rc;
}
int main(int argc,char**argv){if(argc>1&&!strcmp(argv[1],"--duplicates"))return duplicate_cli(argc,argv);if(argc==3&&!strcmp(argv[1],"--video-smoke"))return video_smoke(argv[2]);if(argc>1&&!strcmp(argv[1],"--version")){puts("0.8.5");return 0;}const char *initial=home_path();int smoke=0,requested_theme=-1;for(int i=1;i<argc;i++){if(!strcmp(argv[i],"--smoke-test"))smoke=1;else if(!strcmp(argv[i],"--theme")&&i+1<argc){const char *key=argv[++i];for(int j=0;j<4;j++)if(!strcmp(key,theme_keys[j]))requested_theme=j;if(requested_theme<0){fprintf(stderr,"Unknown theme: %s (classic, grid, city, cyberpunk)\n",key);return 2;}}else if(!strcmp(argv[i],"--limit")&&i+1<argc){int n=atoi(argv[++i]);if(n>0&&n<=SCAN_CAP)scan_limit=n;}else initial=argv[i];}if(!init_core())return 1;SetConfigFlags(FLAG_WINDOW_RESIZABLE);/* GLFW uses the initial title for the X11 WM_CLASS. Keep it stable across releases. */
InitWindow(1250,800,"fsv-ng");if(!IsWindowReady()){close_core();return 2;}SetWindowTitle("FSV-NG 0.8.5 - native preview");SetWindowMinSize(1000,650);font_init();scene_fonts_init();renderer_init();set_theme(smoke?0:requested_theme>=0?requested_theme:theme_load(),0);profile_count=profiles_load(profiles);SetExitKey(KEY_NULL);SetTargetFPS(60);camera.up=(Vector3){0,1,0};camera.fovy=65;camera.projection=CAMERA_PERSPECTIVE;bounds();fit();snprintf(location,sizeof location,"%s",initial);start(location,0,0);
int frames=0,exit_code=0,smoke_stage=0;while(!WindowShouldClose()){poll_scan();dup_poll();media_tick();animation_tick();if(op_job&&job_ready(op_job)){int ok=fileop_take(op_job,notice,sizeof notice);op_job=NULL;log_event(notice);if(ok&&*current){watch_due=GetTime()+.1;if(duplicates)dup_stale=1;}}if(watch_changed()&&live)watch_due=GetTime()+.7;if(preview_job&&job_ready(preview_job)){if(media_pending){int len=0;unsigned char *data=media_take(preview_job,&len,text,sizeof text);if(data){if(preview)media_open(data,len,media_path,text,sizeof text);else free(data);}media_pending=0;}else if(image_pending){int len=0;unsigned char *data=image_take(preview_job,&len,text,sizeof text);if(data&&preview){image_tex=decode_preview(data,len);if(!image_tex.id)snprintf(text,sizeof text,"Unsupported image or dimensions exceed preview limit.");}free(data);}else preview_take(preview_job,text,sizeof text);preview_job=NULL;image_pending=0;}if(recent&&GetTime()>recent_until){free(recent);recent=NULL;rebuild(0);}if(!job&&!op_job&&scene&&((live&&GetTime()>next_scan)||(watch_due>0&&GetTime()>=watch_due))){watch_due=0;start(current,1,0);}int w=GetScreenWidth(),h=GetScreenHeight();vw=w-SIDE;vh=h-BAR-26;int q=smoke&&smoke_stage<20?0:quality_level();float scale=q==0?1.f:q==1?.75f:.50f;int neww=(int)fmaxf(1,vw*scale),newh=(int)fmaxf(1,vh*scale);renderer_performance(q);if(!viewport.id||rw!=neww||rh!=newh){viewport_dirty=1;if(viewport.id)UnloadRenderTexture(viewport);rw=neww;rh=newh;viewport=LoadRenderTexture(rw,rh);if(!viewport.id){exit_code=5;break;}SetTextureFilter(viewport.texture,TEXTURE_FILTER_BILINEAR);}minimap=(Rectangle){w-185,BAR+9,175,175};controls(w,h);
BeginDrawing();ClearBackground(bg);unsigned rev=renderer_revision();int redrawn=0;if(viewport_dirty||rev!=old_revision||old_selection!=selected||old_grid!=show_grid||Vector3DistanceSqr(camera.position,old_camera.position)>.00000001f||Vector3DistanceSqr(camera.target,old_camera.target)>.00000001f||camera.fovy!=old_camera.fovy){redrawn=1;rendered_frames++;viewport_dirty=0;old_revision=rev;old_selection=selected;old_grid=show_grid;old_camera=camera;renderer_prepare(camera);BeginTextureMode(viewport);ClearBackground(bg);renderer_draw(camera);BeginMode3D(camera);if(show_grid&&count&&theme_id==0){float step=fmaxf(1,scene_span/32),cx=(xmin+xmax)/2,cz=(zmin+zmax)/2,r=scene_span*.66f;for(int k=-16;k<=16;k++){float t=k*step;DrawLine3D((Vector3){cx-r,.003f,cz+t},(Vector3){cx+r,.003f,cz+t},(Color){66,81,97,255});DrawLine3D((Vector3){cx+t,.003f,cz-r},(Vector3){cx+t,.003f,cz+r},(Color){66,81,97,255});}}if(scene&&!anim_count){for(int i=0;i<count;i++)draw_selection(&blocks[i]);dup_draw_links();if(tree==LAYOUT_TREE||tree==LAYOUT_TOPOLOGY){for(int i=0;i<count;i++){int j=parent_block[i];if(j<0||(tree==LAYOUT_TREE&&scene->nodes[blocks[i].node].kind!=F_DIR))continue;if(tree==LAYOUT_TOPOLOGY){Color link=theme_id==3?ColorLerp(accent,base_color(blocks[i].node),.40f):accent;DrawLine3D((Vector3){blocks[j].x,.12f,blocks[j].z},(Vector3){blocks[i].x,.12f,blocks[i].z},link);}else DrawLine3D((Vector3){blocks[i].x,.09f,blocks[i].z},(Vector3){blocks[j].x,.09f,blocks[j].z},accent);}}}EndMode3D();EndTextureMode();}renderer_present(viewport.texture,(Rectangle){0,0,(float)rw,-(float)rh},(Rectangle){SIDE,BAR,vw,vh},redrawn);
int modal_before=preview||confirm_open||manage||manage_confirm||show_profiles||dup_open;ui_locked=modal_before;ui(w,h);ui_locked=(!modal_before&&(preview||confirm_open||manage||manage_confirm||show_profiles||dup_open));modal(w,h);ui_locked=0;EndDrawing();
/* Adjust only while rendering changing scenes. Do not interpret the idle FPS cap as GPU pressure. */
if(!smoke&&quality_mode==0&&redrawn){float t=GetFrameTime();if(t>.025f){slow_frames++;fast_frames=0;}else if(t<.0185f){fast_frames++;slow_frames=0;}else{slow_frames=fast_frames=0;}if(slow_frames>=8&&auto_level<2){auto_level++;slow_frames=fast_frames=0;}else if(fast_frames>=180&&auto_level>0){auto_level--;slow_frames=fast_frames=0;}}SetTargetFPS(smoke||redrawn||captured||media_active()?60:30);
if(smoke&&++frames>30&&!job){if(!scene||!count||!renderer_has_shader()||!renderer_has_shadow()||!own_font){exit_code=3;break;}if((theme_id&&!renderer_has_glow())||(show_signs&&!renderer_data_ready())){exit_code=6;break;}if(smoke_stage==0&&redrawn){if(frames<600)continue;fprintf(stderr,"Idle cache was not reused\n");exit_code=7;break;}if(smoke_stage==32){if(duplicate_job){if(frames<600)continue;exit_code=8;break;}if(!duplicates||!duplicates->file_groups){exit_code=8;break;}TakeScreenshot("fsv-native-duplicates.png");}else if(smoke_stage>=24)TakeScreenshot(TextFormat("fsv-native-%s-%s.png",theme_keys[theme_id],tree==LAYOUT_RADIAL?"radial":"topology"));else if(smoke_stage<8)TakeScreenshot(TextFormat("fsv-native-%s-%s.png",theme_keys[theme_id],tree?"treev":"mapv"));else if(smoke_stage<16)TakeScreenshot(TextFormat("fsv-native-%s-face-%d.png",theme_keys[theme_id],(smoke_stage-8)%4));else if(smoke_stage<20)TakeScreenshot(TextFormat("fsv-native-%s-no-signs.png",theme_keys[theme_id]));else TakeScreenshot(TextFormat("fsv-native-%s-quality-%d.png",theme_keys[theme_id],q));if(++smoke_stage>=33)break;if(smoke_stage==32){dup_open_panel();dup_cache=0;dup_start_ui();}else if(smoke_stage>=24){tree=LAYOUT_RADIAL+(smoke_stage-24)%2;show_signs=1;renderer_signs(1);quality_mode=1;set_theme((smoke_stage-24)/2,0);rebuild(1);}else if(smoke_stage>=20){tree=0;show_signs=1;renderer_signs(1);quality_mode=2+(smoke_stage-20)%2;set_theme(2+(smoke_stage-20)/2,0);rebuild(1);}else if(smoke_stage>=16){tree=0;set_theme(smoke_stage-16,0);rebuild(1);show_signs=0;renderer_signs(0);}else if(smoke_stage<8){tree=smoke_stage%2;set_theme(smoke_stage/2,0);rebuild(1);}else{tree=0;set_theme(2+(smoke_stage-8)/4,0);rebuild(1);yaw=yaw_goal=.20f+(smoke_stage-8)%4*PI_F/2;pitch=pitch_goal=.45f;dist=dist_goal=scene_span*.85f;}frames=0;}if(smoke&&frames>600){exit_code=4;break;}}
if(smoke)fprintf(stdout,"Graphical smoke: %u scene redraws, %d stages\n",rendered_frames,smoke_stage);
if(duplicate_job){dup_cancel(duplicate_job);if(dup_action)dup_action_take(duplicate_job,dup_status,sizeof dup_status);else dup_free(dup_take(duplicate_job));}free(dup_order);dup_free(duplicates);if(captured)EnableCursor();close_preview();media_shutdown();watch_close();if(viewport.id)UnloadRenderTexture(viewport);if(map_cache.id)UnloadRenderTexture(map_cache);renderer_close();if(own_cyber)UnloadFont(cyber_font);if(own_mono)UnloadFont(mono_font);if(own_font)UnloadFont(ui_font);CloseWindow();if(job)scan_free(job_take(job));if(preview_job){if(media_pending){int n;free(media_take(preview_job,&n,text,sizeof text));}else if(image_pending){int n;free(image_take(preview_job,&n,text,sizeof text));}else preview_take(preview_job,text,sizeof text);}if(op_job)fileop_take(op_job,notice,sizeof notice);free(rows_list);free(recent);scan_free(scene);close_core();return exit_code;}
