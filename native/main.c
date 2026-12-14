#include "core.h"
#include "raylib.h"
#include "raymath.h"
#include "render_scene.h"
#include "image_preview.h"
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
static Block blocks[MAX_BLOCKS];static int count,depth=2,tree,uniform,selected=-1,mode,live=1;
static Scan *scene;static Job *job,*preview_job;static char open_path[PATH_CAP];static int ui_locked;static char location[PATH_CAP],current[PATH_CAP],pending[PATH_CAP],notice[512],history[12][PATH_CAP];
static int hist,refreshing,editing,scroll,preview,preview_scroll,confirm_open,captured;
static int image_pending,show_labels=1,show_grid=1,show_map=1,shadow_level=2,color_mode,sort_mode=1,sort_desc=1;
static int *rows_list,rows_count;static double last_click;static int last_clicked=-1;static Vector2 click_start;
static Font ui_font;static int own_font;static Texture2D image_tex;static float image_zoom=1;
static unsigned char *recent;static double recent_until;
static char activity[12][180];static int activity_count,show_activity;
static float yaw_goal=.8f,pitch_goal=.65f,dist_goal=48;static Vector3 target_goal;
static char text[16384],filter[128];static int filtering;static double next_scan;
static Vector3 target={0,0,0},eye={0,4,-12};static float yaw=.8f,pitch=.68f,dist=48,flyyaw=0,flypitch=0,speed=9,scene_span=50;
static Camera3D camera;static Rectangle minimap;
static float xmin,xmax,zmin,zmax;
static Color bg={15,22,32,255},panel={24,35,49,255},muted={154,177,194,255},accent={65,188,229,255};
static void rebuild(int frame);
static void fit(void);
static void enter_node(void);
static void msg(const char*s){snprintf(notice,sizeof notice,"%s",s);}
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
static void text_draw(const char*s,int x,int y,int size,Color c){DrawTextEx(ui_font,s,(Vector2){(float)x,(float)y},(float)size,.2f,c);}
static int text_width(const char*s,int size){return (int)ceilf(MeasureTextEx(ui_font,s,(float)size,.2f).x);}
#define DrawText text_draw
#define MeasureText text_width
static void log_event(const char*s){if(activity_count==12){memmove(activity,activity+1,11*sizeof activity[0]);activity_count--;}snprintf(activity[activity_count++],sizeof activity[0],"%s",s);}
static int button(Rectangle r,const char *s,int active){int hover=CheckCollisionPointRec(GetMousePosition(),r);DrawRectangleRounded(r,.23f,5,active?(Color){36,101,131,255}:hover?(Color){51,72,92,255}:(Color){35,49,64,255});int size=15;while(size>12&&MeasureText(s,size)>r.width-10)size--;DrawText(s,(int)(r.x+(r.width-MeasureText(s,size))/2),(int)(r.y+(r.height-size)/2),size,RAYWHITE);return !ui_locked&&hover&&IsMouseButtonPressed(MOUSE_BUTTON_LEFT);}
static void label_fit(const char*s,int x,int y,int w,int size,Color c){if(w<=0)return;if(MeasureText(s,size)<=w){DrawText(s,x,y,size,c);return;}char buf[1024];snprintf(buf,sizeof buf,"%s",s);size_t n=strlen(buf);while(n&&MeasureText(buf,size)+MeasureText("…",size)>w){do{n--;}while(n&&((unsigned char)buf[n]&0xc0)==0x80);buf[n]=0;}DrawText(buf,x,y,size,c);DrawText("…",x+MeasureText(buf,size),y,size,c);}
static Color base_color(int i){Node*n=&scene->nodes[i];if(recent&&recent[i]&&GetTime()<recent_until)return recent[i]==1?(Color){88,220,150,255}:(Color){245,184,79,255};if(color_mode==1){float x=Clamp(log10f(1.f+(float)n->size)/11.f,0,1);return ColorLerp((Color){65,150,206,255},(Color){245,137,75,255},x);}if(color_mode==2){double stamp=(double)n->mtime;
#ifdef _WIN32
if(strncmp(current,"sftp://",7))stamp=stamp/10000000.0-11644473600.0;
#endif
float x=(float)Clamp((float)(difftime(time(NULL),(time_t)stamp)/2592000.),0,1);return ColorLerp((Color){100,217,155,255},(Color){81,105,154,255},x);}if(n->kind==F_DIR)return (Color){68,128,160,255};if(n->kind==LINK)return (Color){178,117,210,255};if(n->kind==OTHER)return GRAY;const char*ext=strrchr(n->name,'.');if(ext&&(!strcmp(ext,".png")||!strcmp(ext,".jpg")||!strcmp(ext,".jpeg")))return (Color){207,131,91,255};if(ext&&(!strcmp(ext,".mp4")||!strcmp(ext,".mp3")||!strcmp(ext,".mkv")))return (Color){179,104,156,255};if(ext&&(!strcmp(ext,".c")||!strcmp(ext,".py")||!strcmp(ext,".rs")||!strcmp(ext,".js")))return (Color){101,188,143,255};return (Color){101,157,211,255};}
static Color node_color(int i){return i==selected?(Color){255,208,92,255}:base_color(i);}
static int cmp_rows(const void *a,const void *b){int i=*(const int*)a,j=*(const int*)b;Node*x=&scene->nodes[i],*y=&scene->nodes[j];if((x->kind==F_DIR)!=(y->kind==F_DIR))return x->kind==F_DIR?-1:1;int r=0;if(sort_mode==1)r=x->size<y->size?-1:x->size>y->size?1:0;else if(sort_mode==2)r=x->mtime<y->mtime?-1:x->mtime>y->mtime?1:0;if(!r)r=strcmp(x->name,y->name);return sort_desc?-r:r;}
static void sort_rows(void){free(rows_list);rows_list=NULL;rows_count=0;if(!scene||!scene->count)return;rows_list=malloc((size_t)scene->count*sizeof(int));if(!rows_list)return;for(int i=scene->nodes[0].first;i>=0;i=scene->nodes[i].next)rows_list[rows_count++]=i;qsort(rows_list,rows_count,sizeof(int),cmp_rows);}
static void close_preview(void){preview=0;if(image_tex.id){UnloadTexture(image_tex);image_tex=(Texture2D){0};}image_zoom=1;}
static void bounds(void){xmin=zmin=1e30f;xmax=zmax=-1e30f;for(int i=0;i<count;i++){Block*b=&blocks[i];xmin=fminf(xmin,b->x-b->w/2);xmax=fmaxf(xmax,b->x+b->w/2);zmin=fminf(zmin,b->z-b->d/2);zmax=fmaxf(zmax,b->z+b->d/2);}if(!count){xmin=zmin=-10;xmax=zmax=10;}scene_span=fmaxf(10,fmaxf(xmax-xmin,zmax-zmin));}
static void fit(void){target_goal=(Vector3){(xmin+xmax)/2,0,(zmin+zmax)/2};dist_goal=scene_span*1.6f;yaw_goal=.8f;pitch_goal=.65f;mode=0;if(captured){EnableCursor();captured=0;}}
static void rebuild(int frame){count=make_layout(scene,blocks,MAX_BLOCKS,depth,tree,uniform);bounds();if(scene)renderer_rebuild(blocks,count,base_color,xmin,xmax,zmin,zmax);if(frame){fit();target=target_goal;dist=dist_goal;yaw=yaw_goal;pitch=pitch_goal;}}
static void start(const char*p,int refresh,int remember){if(job){msg("A scan is already running.");return;}if(!p||!*p)return;char tmp[PATH_CAP];snprintf(tmp,sizeof tmp,"%s",p);if(remember&&scene&&strcmp(current,tmp)){if(hist==12){memmove(history,history+1,11*sizeof history[0]);hist--;}snprintf(history[hist++],PATH_CAP,"%s",current);}snprintf(pending,sizeof pending,"%s",tmp);job=job_start(tmp,SCAN_CAP);refreshing=refresh;if(!job)msg("Could not start scanner.");else msg(refresh?"Refreshing filesystem...":"Scanning filesystem...");}
static Scan *snapshot_sort;
static int snapshot_cmp(const void*a,const void*b){return strcmp(snapshot_sort->nodes[*(const int*)a].path,snapshot_sort->nodes[*(const int*)b].path);}
static void sort_snapshot(Scan*s,int*ids){snapshot_sort=s;qsort(ids,s->count,sizeof(int),snapshot_cmp);}
static int lookup_snapshot(Scan*s,int*ids,const char*p){int a=0,b=s->count;while(a<b){int m=(a+b)/2,c=strcmp(s->nodes[ids[m]].path,p);if(!c)return ids[m];if(c<0)a=m+1;else b=m;}return -1;}
static void poll_scan(void){if(job&&job_ready(job)){Scan*s=job_take(job);job=NULL;if(s&&s->count){char old[PATH_CAP]="";int prev=scene?scene->count:0;uint64_t bytes=scene&&prev?scene->nodes[0].size:0;if(refreshing&&scene&&selected>=0&&selected<scene->count)snprintf(old,sizeof old,"%s",scene->nodes[selected].path);free(recent);recent=NULL;if(refreshing&&scene&&!strcmp(current,pending)){recent=calloc((size_t)s->count,1);int changes=0;
if(recent){/* Sort snapshot paths once, then use binary search for O(n log n) diff. */
int *old_ids=malloc((size_t)scene->count*sizeof(int));if(old_ids){for(int z=0;z<scene->count;z++)old_ids[z]=z;sort_snapshot(scene,old_ids);
for(int z=1;z<s->count;z++){Node *v=&s->nodes[z];int old_id=lookup_snapshot(scene,old_ids,v->path);if(old_id<0&&!scene->partial){recent[z]=1;changes++;if(changes<=8)log_event(TextFormat("Created: %s",v->name));}else if(old_id>=0&&(v->kind!=scene->nodes[old_id].kind||v->mtime!=scene->nodes[old_id].mtime||(!v->partial&&!scene->nodes[old_id].partial&&v->size!=scene->nodes[old_id].size))){recent[z]=2;changes++;if(changes<=8)log_event(TextFormat("Modified: %s",v->name));}}
free(old_ids);if(!s->partial){int *new_ids=malloc((size_t)s->count*sizeof(int));if(new_ids){for(int z=0;z<s->count;z++)new_ids[z]=z;sort_snapshot(s,new_ids);for(int z=1;z<scene->count;z++)if(lookup_snapshot(s,new_ids,scene->nodes[z].path)<0){changes++;if(changes<=8)log_event(TextFormat("Deleted: %s",scene->nodes[z].name));}free(new_ids);}}
if(changes>8)log_event(TextFormat("... %d additional changes",changes-8));}recent_until=GetTime()+8;}}
scan_free(scene);scene=s;sort_rows();selected=*old?find_node(scene,old):-1;snprintf(current,sizeof current,"%s",pending);if(!editing)snprintf(location,sizeof location,"%s",current);rebuild(!refreshing);if(!refreshing){scroll=0;close_preview();}snprintf(notice,sizeof notice,"%s%d entries, %s%s",refreshing?"Refreshed: ":"",s->count,s->partial?"partial scan":"complete scan",refreshing&&(prev!=s->count||bytes!=s->nodes[0].size)?" (changes detected)":"");}else{msg(s&&*s->error?s->error:"Scan failed.");scan_free(s);}next_scan=GetTime()+30;}}
static void enter_node(void){if(!scene||selected<0||selected>=scene->count)return;Node*n=&scene->nodes[selected];if(n->kind==F_DIR)start(n->path,0,1);else if(n->kind==FILE_NODE){if(preview_job){msg("A preview read is already running.");return;}close_preview();preview=1;preview_scroll=0;snprintf(text,sizeof text,"Loading bounded preview...");image_pending=image_extension(n->path);preview_job=image_pending?image_start(n->path):preview_start(n->path);if(!preview_job)snprintf(text,sizeof text,"Could not start preview.");}else msg("Links and special files are not opened.");}
static float ground(float x,float z,float old);
static void switch_mode(int m){if(m==mode)return;if(captured){EnableCursor();captured=0;}if(mode==0&&m){eye=(Vector3){target.x,4,target.z-scene_span*.60f};flyyaw=0;flypitch=0;}if(m==1)eye.y=ground(eye.x,eye.z,1e6f)+1.7f;mode=m;}
static Vector3 direction(void){return (Vector3){sinf(flyyaw)*cosf(flypitch),sinf(flypitch),cosf(flyyaw)*cosf(flypitch)};}
static float ground(float x,float z,float old){float y=0;for(int i=0;i<count;i++){Block*b=&blocks[i];float top=b->y+b->h/2;if(fabsf(x-b->x)<b->w/2+.18f&&fabsf(z-b->z)<b->d/2+.18f&&top<=old+.55f)y=fmaxf(y,top);}return y;}
static int blocked(float x,float z,float floor){for(int i=0;i<count;i++){Block*b=&blocks[i];float bottom=b->y-b->h/2,top=b->y+b->h/2;if(fabsf(x-b->x)<b->w/2+.17f&&fabsf(z-b->z)<b->d/2+.17f&&top>floor+.55f&&bottom<floor+1.6f)return 1;}return 0;}
static BoundingBox box(Block*b){return (BoundingBox){{b->x-b->w/2,b->y-b->h/2,b->z-b->d/2},{b->x+b->w/2,b->y+b->h/2,b->z+b->d/2}};}
static int pick(Ray r){float best=1e30f;int found=-1;for(int i=0;i<count;i++){RayCollision c=GetRayCollisionBox(r,box(&blocks[i]));if(c.hit&&c.distance<best){best=c.distance;found=blocks[i].node;}}return found;}
static Vector2 map_point(float x,float z){float span=fmaxf(1,scene_span);return (Vector2){minimap.x+minimap.width/2+(x-(xmin+xmax)/2)/span*(minimap.width-12),minimap.y+minimap.height/2+(z-(zmin+zmax)/2)/span*(minimap.height-12)};}
static void controls(int w,int h){Vector2 mouse=GetMousePosition(),delta=GetMouseDelta();int view=mouse.x>SIDE&&mouse.y>BAR&&mouse.y<h-28&&(!show_map||!CheckCollisionPointRec(mouse,minimap));float dt=fminf(GetFrameTime(),.05f);
if(!editing&&!filtering&&!preview&&!confirm_open){
if(IsKeyPressed(KEY_HOME))fit();if(IsKeyPressed(KEY_M))show_map=!show_map;if(IsKeyPressed(KEY_G))show_grid=!show_grid;if(IsKeyPressed(KEY_V))switch_mode((mode+1)%3);if(IsKeyPressed(KEY_F))fit();if(IsKeyPressed(KEY_ESCAPE)&&captured){EnableCursor();captured=0;}
if(IsKeyPressed(KEY_L)&&mode){if(captured)EnableCursor();else DisableCursor();captured=!captured;}
if(IsKeyPressed(KEY_R)&&!mode)start(current,1,0);
if(mode==0){if(view&&IsMouseButtonDown(MOUSE_BUTTON_LEFT)){yaw_goal-=delta.x*.007f;pitch_goal=Clamp(pitch_goal+delta.y*.006f,.08f,1.48f);yaw=yaw_goal;pitch=pitch_goal;}if(view&&IsMouseButtonDown(MOUSE_BUTTON_RIGHT)){float k=dist*.0018f;target.x-=delta.x*cosf(yaw)*k;target.z+=delta.x*sinf(yaw)*k;target.y+=delta.y*k;target_goal=target;}if(view)dist_goal=Clamp(dist_goal*expf(-GetMouseWheelMove()*.14f),.5f,scene_span*8+100);if(IsKeyDown(KEY_LEFT))yaw_goal+=dt;if(IsKeyDown(KEY_RIGHT))yaw_goal-=dt;float ease=1-expf(-dt*13);dist=Lerp(dist,dist_goal,ease);yaw=Lerp(yaw,yaw_goal,ease);pitch=Lerp(pitch,pitch_goal,ease);target=Vector3Lerp(target,target_goal,ease);
camera.position=Vector3Add(target,(Vector3){dist*sinf(yaw)*cosf(pitch),dist*sinf(pitch),dist*cosf(yaw)*cosf(pitch)});camera.target=target;}
else{if(captured||(view&&IsMouseButtonDown(MOUSE_BUTTON_RIGHT))){flyyaw-=delta.x*.0035f;flypitch=Clamp(flypitch-delta.y*.0035f,-1.5f,1.5f);}if(view||captured)speed=Clamp(speed*expf(GetMouseWheelMove()*.14f),1,70);Vector3 f=direction(),right={-cosf(flyyaw),0,sinf(flyyaw)},move={0};
if(mode==1){f.y=0;f=Vector3Normalize(f);}if(IsKeyDown(KEY_W))move=Vector3Add(move,f);if(IsKeyDown(KEY_S))move=Vector3Subtract(move,f);if(IsKeyDown(KEY_D))move=Vector3Add(move,right);if(IsKeyDown(KEY_A))move=Vector3Subtract(move,right);if(mode==2){if(IsKeyDown(KEY_SPACE))move.y++;if(IsKeyDown(KEY_Q))move.y--;}
float boost=IsKeyDown(KEY_LEFT_SHIFT)?3:1;move=Vector3Scale(Vector3Normalize(move),dt*speed*boost);
if(mode==2)eye=Vector3Add(eye,move);else{int steps=(int)ceilf(Vector3Length(move)/.12f);if(steps<1)steps=1;move=Vector3Scale(move,1.f/steps);for(int k=0;k<steps;k++){float floor=eye.y-1.7f;if(!blocked(eye.x+move.x,eye.z,floor))eye.x+=move.x;if(!blocked(eye.x,eye.z+move.z,floor))eye.z+=move.z;eye.y=ground(eye.x,eye.z,floor)+1.7f;}}
camera.position=eye;camera.target=Vector3Add(eye,direction());if(IsKeyPressed(KEY_R)||IsKeyPressed(KEY_E)){Ray r={eye,direction()};selected=pick(r);if(IsKeyPressed(KEY_E))enter_node();}}
if(show_map&&!captured&&CheckCollisionPointRec(mouse,minimap)&&IsMouseButtonPressed(MOUSE_BUTTON_LEFT)){float span=scene_span;float x=(mouse.x-minimap.x-minimap.width/2)/(minimap.width-12)*span+(xmin+xmax)/2,z=(mouse.y-minimap.y-minimap.height/2)/(minimap.height-12)*span+(zmin+zmax)/2;if(!mode){target_goal.x=x;target_goal.z=z;}else{eye.x=x;eye.z=z;if(mode==1)eye.y=ground(x,z,1e6f)+1.7f;}}
if(view&&!captured&&IsMouseButtonPressed(MOUSE_BUTTON_LEFT))click_start=mouse;if(view&&!captured&&IsMouseButtonReleased(MOUSE_BUTTON_LEFT)&&Vector2Distance(click_start,mouse)<5){int id=pick(GetScreenToWorldRay(mouse,camera));selected=id;if(id>=0&&id==last_clicked&&GetTime()-last_click<.4)enter_node();last_clicked=id;last_click=GetTime();}
}
camera.up=(Vector3){0,1,0};camera.fovy=mode?65:48;camera.projection=CAMERA_PERSPECTIVE;
}
static void draw_selection(Block*b){if(b->node==selected)DrawCubeWiresV((Vector3){b->x,b->y,b->z},(Vector3){b->w+.04f,b->h+.04f,b->d+.04f},YELLOW);}
static void input_text(char*buf,size_t cap){int cp;while((cp=GetCharPressed())>0){int len=0;const char*s=CodepointToUTF8(cp,&len);size_t n=strlen(buf);if(n+(size_t)len<cap)memcpy(buf+n,s,(size_t)len+1);}if(IsKeyPressed(KEY_BACKSPACE)||IsKeyPressedRepeat(KEY_BACKSPACE)){size_t n=strlen(buf);if(n){do{n--;}while(n&&((unsigned char)buf[n]&0xc0)==0x80);buf[n]=0;}}if(IsKeyDown(KEY_LEFT_CONTROL)&&IsKeyPressed(KEY_A))buf[0]=0;if(IsKeyDown(KEY_LEFT_CONTROL)&&IsKeyPressed(KEY_V)){const char*s=GetClipboardText();if(s)snprintf(buf,cap,"%s",s);}}
static int ui_press(void){return !ui_locked&&IsMouseButtonPressed(MOUSE_BUTTON_LEFT);}
static void ui(int w,int h){
DrawRectangle(0,0,w,BAR,panel);DrawRectangle(0,BAR,SIDE,h-BAR,panel);DrawText("FSV-NG  0.5.3",12,8,22,accent);
if(button((Rectangle){253,6,65,29},"MapV",!tree)){tree=0;rebuild(1);}if(button((Rectangle){322,6,66,29},"TreeV",tree)){tree=1;rebuild(1);}if(button((Rectangle){392,6,72,29},"Orbit",!mode))switch_mode(0);if(button((Rectangle){468,6,65,29},"Walk",mode==1))switch_mode(1);if(button((Rectangle){537,6,54,29},"Fly",mode==2))switch_mode(2);
if(button((Rectangle){595,6,77,29},"Refresh",0))start(current,1,0);if(button((Rectangle){676,6,66,29},"Live",live))live=!live;if(button((Rectangle){746,6,81,29},uniform?"Uniform":"Size height",uniform)){uniform=!uniform;rebuild(0);}if(button((Rectangle){831,6,30,29},"-",0)&&depth>1){depth--;rebuild(0);}DrawText(TextFormat("D%d",depth),865,13,15,muted);if(button((Rectangle){891,6,30,29},"+",0)&&depth<5){depth++;rebuild(0);}
if(button((Rectangle){8,42,55,34},"Back",0)&&hist&&!job){hist--;start(history[hist],0,0);}if(button((Rectangle){67,42,44,34},"Up",0)){char p[PATH_CAP];if(parent_path(current,p,sizeof p))start(p,0,1);}Rectangle r={115,42,(float)w-190,34};DrawRectangleRec(r,editing?(Color){53,77,91,255}:bg);if(CheckCollisionPointRec(GetMousePosition(),r)&&ui_press()){editing=1;filtering=0;}else if(ui_press()&&!CheckCollisionPointRec(GetMousePosition(),r))editing=0;if(editing&&!ui_locked){input_text(location,sizeof location);if(IsKeyPressed(KEY_ENTER)){editing=0;start(location,0,1);}if(IsKeyPressed(KEY_ESCAPE))editing=0;}const char*shown=location;while(*shown&&MeasureText(shown,16)>r.width-12)shown++;label_fit(shown,121,52,(int)r.width-12,16,RAYWHITE);if(button((Rectangle){w-70,42,62,34},"Go",0))start(location,0,1);
if(button((Rectangle){8,82,60,30},"Fit",0))fit();
if(button((Rectangle){72,82,65,30},"Home",0))start(home_path(),0,1);
if(button((Rectangle){141,82,70,30},"Labels",show_labels))show_labels=!show_labels;
if(button((Rectangle){215,82,64,30},"Grid",show_grid))show_grid=!show_grid;
if(button((Rectangle){283,82,83,30},"Minimap",show_map))show_map=!show_map;
const char *sh[]={"Shadow off","Shadow low","Shadow high","Shadow ultra"};
if(button((Rectangle){370,82,108,30},sh[shadow_level],shadow_level)){shadow_level=(shadow_level+1)%4;int q[]={0,1024,2048,4096};renderer_shadows(q[shadow_level]);}
const char *colors[]={"Color: type","Color: size","Color: age"};
if(button((Rectangle){482,82,102,30},colors[color_mode],0)){color_mode=(color_mode+1)%3;rebuild(0);}
if(button((Rectangle){588,82,92,30},"Activity",show_activity))show_activity=!show_activity;
if(button((Rectangle){684,82,120,30},"Connect SFTP",0)){snprintf(location,sizeof location,"sftp://user@host/path");editing=1;filtering=0;}
DrawText("DIRECTORY",12,BAR+8,16,muted);Rectangle fr={10,BAR+30,SIDE-20,28};DrawRectangleRec(fr,filtering?(Color){53,77,91,255}:bg);if(ui_press()){filtering=CheckCollisionPointRec(GetMousePosition(),fr);if(filtering)editing=0;}if(filtering&&!ui_locked){input_text(filter,sizeof filter);scroll=0;if(IsKeyPressed(KEY_ESCAPE)||IsKeyPressed(KEY_ENTER))filtering=0;}label_fit(*filter?filter:"Filter filenames...",16,BAR+36,SIDE-32,15,*filter?RAYWHITE:muted);
int top=BAR+93,bottom=h-180,rows=(bottom-top)/26;if(rows<1)rows=1;Vector2 mouse=GetMousePosition();if(!ui_locked&&mouse.x<SIDE&&mouse.y>=top&&mouse.y<bottom)scroll=(int)fmaxf(0,scroll-GetMouseWheelMove()*3);
if(button((Rectangle){10,BAR+61,142,27},sort_mode==0?"Name (sorted)":"Name",sort_mode==0)){if(sort_mode==0)sort_desc=!sort_desc;else{sort_mode=0;sort_desc=0;}sort_rows();scroll=0;}if(button((Rectangle){156,BAR+61,85,27},"Size",sort_mode==1)){if(sort_mode==1)sort_desc=!sort_desc;else{sort_mode=1;sort_desc=1;}sort_rows();scroll=0;}if(button((Rectangle){245,BAR+61,95,27},"Modified",sort_mode==2)){if(sort_mode==2)sort_desc=!sort_desc;else{sort_mode=2;sort_desc=1;}sort_rows();scroll=0;}
if(scene&&scene->count){int index=0,drawn=0;for(int ri=0;ri<rows_count;ri++){int i=rows_list[ri];Node*n=&scene->nodes[i];if(*filter&&!strstr(n->name,filter))continue;if(index++<scroll)continue;if(drawn>=rows)break;int y=top+26*drawn++;Rectangle rr={8,y,SIDE-16,25};int hover=CheckCollisionPointRec(mouse,rr);if(i==selected||hover)DrawRectangleRec(rr,i==selected?(Color){52,91,115,255}:(Color){39,56,71,255});char size[32];size_text(n->size,size,sizeof size);DrawText(n->kind==F_DIR?"D":n->kind==LINK?"L":"F",13,y+3,15,node_color(i));label_fit(n->name,31,y+4,SIDE-142,16,RAYWHITE);DrawText(size,SIDE-14-MeasureText(size,15),y+4,15,muted);if(hover&&ui_press()){selected=i;close_preview();if(i==last_clicked&&GetTime()-last_click<.4)enter_node();last_clicked=i;last_click=GetTime();}}if(index<=scroll&&scroll)scroll=0;}
DrawLine(8,bottom,SIDE-8,bottom,muted);if(scene&&selected>=0&&selected<scene->count){Node*n=&scene->nodes[selected];char sz[40];size_text(n->size,sz,sizeof sz);label_fit(n->name,12,bottom+9,SIDE-24,18,RAYWHITE);DrawText(TextFormat("%s%s  |  %s",n->partial?">= ":"",sz,n->kind==F_DIR?"Directory":n->kind==FILE_NODE?"File":n->kind==LINK?"Link":"Special"),12,bottom+32,16,muted);label_fit(n->path,12,bottom+51,SIDE-24,14,muted);if(button((Rectangle){10,bottom+74,158,31},n->kind==F_DIR?"Enter directory":"Preview file",0))enter_node();if(n->kind==FILE_NODE&&strncmp(n->path,"sftp://",7)&&button((Rectangle){172,bottom+74,168,31},"Open externally",0)){snprintf(open_path,sizeof open_path,"%s",n->path);confirm_open=1;}}
DrawText("V mode / F fit / L mouse-look",10,h-58,14,muted);DrawText("WASD / Space,Q fly / E inspect",10,h-39,14,muted);
DrawRectangle(0,h-26,w,26,(Color){17,25,36,255});label_fit(notice,12,h-21,w-24,14,muted);
if(show_map){DrawRectangleRec(minimap,(Color){14,22,33,230});DrawRectangleLinesEx(minimap,1,muted);for(int i=0;i<count;i++){Block*b=&blocks[i];Vector2 p=map_point(b->x,b->z);float k=(minimap.width-12)/scene_span;DrawRectangle((int)(p.x-b->w*k/2),(int)(p.y-b->d*k/2),(int)fmaxf(1,b->w*k),(int)fmaxf(1,b->d*k),node_color(b->node));}Vector2 p=map_point(mode?eye.x:target.x,mode?eye.z:target.z);DrawCircleV(p,4,YELLOW);}
if(show_activity){int ay=h-28-((activity_count+2)*22);int ax=w-360;DrawRectangle(ax,ay,350,h-28-ay,(Color){18,29,42,245});DrawText("Filesystem activity",ax+10,ay+8,17,accent);for(int z=0;z<activity_count;z++)label_fit(activity[z],ax+10,ay+32+22*z,330,14,RAYWHITE);}
if(mode){DrawLine(w/2-8,h/2,w/2+8,h/2,RAYWHITE);DrawLine(w/2,h/2-8,w/2,h/2+8,RAYWHITE);DrawText(TextFormat("%s %.1fx",mode==1?"WALK":"FLY",speed/9),SIDE+12,BAR+12,18,RAYWHITE);}
}
static void modal(int w,int h){if(!preview&&!confirm_open)return;DrawRectangle(0,0,w,h,(Color){0,0,0,170});Rectangle r={SIDE+20,BAR+20,(float)w-SIDE-40,(float)h-BAR-60};DrawRectangleRec(r,panel);if(button((Rectangle){r.x+r.width-90,r.y+10,78,30},"Close",0)||IsKeyPressed(KEY_ESCAPE)){close_preview();confirm_open=0;return;}if(confirm_open){DrawText("Open this file in the system's default application?",r.x+15,r.y+65,18,RAYWHITE);label_fit(open_path,(int)r.x+15,(int)r.y+92,(int)r.width-30,15,muted);DrawText("Only open files you trust.",r.x+15,r.y+112,15,muted);if(button((Rectangle){r.x+15,r.y+130,110,32},"Open file",0)){if(!open_local(open_path))msg("Could not open file.");confirm_open=0;}return;}
if(image_tex.id){DrawText(TextFormat("Image preview  |  %d × %d",image_tex.width,image_tex.height),r.x+12,r.y+15,18,RAYWHITE);image_zoom=Clamp(image_zoom*expf(GetMouseWheelMove()*.15f),.25f,6);float k=fminf((r.width-28)/image_tex.width,(r.height-75)/image_tex.height)*image_zoom;float dw=image_tex.width*k,dh=image_tex.height*k;BeginScissorMode((int)r.x+12,(int)r.y+52,(int)r.width-24,(int)r.height-64);DrawTexturePro(image_tex,(Rectangle){0,0,(float)image_tex.width,(float)image_tex.height},(Rectangle){r.x+(r.width-dw)/2,r.y+52+(r.height-64-dh)/2,dw,dh},(Vector2){0,0},0,WHITE);EndScissorMode();return;}
DrawText("Read-only preview",r.x+12,r.y+15,18,RAYWHITE);preview_scroll=(int)fmaxf(0,preview_scroll-GetMouseWheelMove()*3);int y=(int)r.y+54,skip=preview_scroll;const char*p=text;while(*p&&y<r.y+r.height-24){const char*e=strchr(p,'\n');size_t n=e?(size_t)(e-p):strlen(p);if(skip)skip--;else{char line[1024];if(n>=sizeof line)n=sizeof line-1;memcpy(line,p,n);line[n]=0;label_fit(line,(int)r.x+12,y,(int)r.width-24,15,RAYWHITE);y+=20;}if(!e)break;p=e+1;}}
int main(int argc,char**argv){if(argc>1&&!strcmp(argv[1],"--version")){puts("0.5.3");return 0;}if(!init_core())return 1;SetConfigFlags(FLAG_WINDOW_RESIZABLE|FLAG_MSAA_4X_HINT);InitWindow(1250,800,"FSV-NG 0.5.3 - native preview");if(!IsWindowReady()){close_core();return 2;}SetWindowMinSize(1000,650);font_init();renderer_init();SetExitKey(KEY_NULL);SetTargetFPS(60);camera.up=(Vector3){0,1,0};camera.fovy=48;camera.projection=CAMERA_PERSPECTIVE;bounds();fit();int smoke=argc>1&&!strcmp(argv[1],"--smoke-test");snprintf(location,sizeof location,"%s",smoke?(argc>2?argv[2]:home_path()):(argc>1?argv[1]:home_path()));start(location,0,0);
int frames=0,exit_code=0;while(!WindowShouldClose()){poll_scan();if(preview_job&&job_ready(preview_job)){if(image_pending){int len=0;unsigned char *data=image_take(preview_job,&len,text,sizeof text);if(data&&preview){image_tex=decode_preview(data,len);if(!image_tex.id)snprintf(text,sizeof text,"Unsupported image or dimensions exceed preview limit.");}free(data);}else preview_take(preview_job,text,sizeof text);preview_job=NULL;image_pending=0;}if(recent&&GetTime()>recent_until){free(recent);recent=NULL;rebuild(0);}if(live&&!job&&scene&&GetTime()>next_scan)start(current,1,0);int w=GetScreenWidth(),h=GetScreenHeight();minimap=(Rectangle){w-185,BAR+9,175,175};controls(w,h);
BeginDrawing();ClearBackground(bg);renderer_draw(camera);BeginMode3D(camera);if(show_grid&&count){float step=fmaxf(1,scene_span/32),cx=(xmin+xmax)/2,cz=(zmin+zmax)/2,r=scene_span*.66f;for(int k=-16;k<=16;k++){float t=k*step;DrawLine3D((Vector3){cx-r,.003f,cz+t},(Vector3){cx+r,.003f,cz+t},(Color){66,81,97,255});DrawLine3D((Vector3){cx+t,.003f,cz-r},(Vector3){cx+t,.003f,cz+r},(Color){66,81,97,255});}}if(scene){for(int i=0;i<count;i++)draw_selection(&blocks[i]);if(tree){for(int i=0;i<count;i++){int id=blocks[i].node;if(scene->nodes[id].kind!=F_DIR||scene->nodes[id].parent<0)continue;for(int j=0;j<count;j++)if(blocks[j].node==scene->nodes[id].parent){DrawLine3D((Vector3){blocks[i].x,.1f,blocks[i].z},(Vector3){blocks[j].x,.1f,blocks[j].z},accent);break;}}}}EndMode3D();
if(scene&&show_labels){Rectangle used[28];int n=0;for(int pass=0;pass<2;pass++)for(int i=0;i<count&&n<28;i++){Block*b=&blocks[i];int id=b->node;if((pass==0&&id!=selected)||(pass==1&&(id==selected||scene->nodes[id].kind!=F_DIR||id==0)))continue;
Vector3 pos={b->x,b->y+b->h/2+.12f,b->z},d=Vector3Subtract(pos,camera.position);if(Vector3DotProduct(d,Vector3Subtract(camera.target,camera.position))<=0)continue;Vector2 p=GetWorldToScreen(pos,camera);if(p.x<SIDE+4||p.x>w-(show_map?185:5)||p.y<BAR+6||p.y>h-48)continue;
Ray ray={camera.position,Vector3Normalize(d)};int hit=pick(ray);if(hit>=0&&hit!=id)continue;
const char *name=scene->nodes[id].name;int tw=MeasureText(name,14)+12;if(tw>210)tw=210;Rectangle r={p.x-tw/2,p.y-20,(float)tw,21};if(r.x<SIDE+3||r.x+r.width>w-5)continue;int overlap=0;for(int k=0;k<n;k++)if(CheckCollisionRecs(r,used[k])){overlap=1;break;}if(overlap)continue;used[n++]=r;DrawRectangleRounded(r,.25f,5,(Color){12,21,32,218});label_fit(name,(int)r.x+6,(int)r.y+3,tw-12,14,id==selected?YELLOW:RAYWHITE);}}
ui_locked=preview||confirm_open;ui(w,h);ui_locked=0;modal(w,h);EndDrawing();if(smoke&&++frames>30&&!job){if(!scene||!count||!renderer_has_shader()||!own_font)exit_code=3;TakeScreenshot("fsv-native-smoke.png");break;}if(smoke&&frames>600){exit_code=4;break;}}
if(captured)EnableCursor();close_preview();renderer_close();if(own_font)UnloadFont(ui_font);CloseWindow();if(job)scan_free(job_take(job));if(preview_job){if(image_pending){int n;free(image_take(preview_job,&n,text,sizeof text));}else preview_take(preview_job,text,sizeof text);}free(rows_list);free(recent);scan_free(scene);close_core();return exit_code;}
