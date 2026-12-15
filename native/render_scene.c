#include "render_scene.h"
#include "layouts.h"
#include "raymath.h"
#include "rlgl.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

/* Directional shadow mapping follows the raylib 5.5 shadowmap example
 * by TheManTheMythTheGameDev, zlib/libpng license. The mesh, lighting
 * and cache implementation below are specific to FSV-NG. */
static const char *vs =
"#version 330\n"
"in vec3 vertexPosition;in vec3 vertexNormal;in vec4 vertexColor;in vec2 vertexTexCoord;\n"
"uniform mat4 mvp;out vec3 p;out vec3 n;out vec4 c;out vec2 uv;\n"
"void main(){p=vertexPosition;n=vertexNormal;c=vertexColor;uv=vertexTexCoord;gl_Position=mvp*vec4(p,1.0);}\n"
"";
static const char *fs =
"#version 330\n"
"in vec3 p;in vec3 n;in vec4 c;in vec2 uv;out vec4 finalColor;\n"
"uniform vec3 eye,lightDir,viewFrom;uniform mat4 lightVP;uniform sampler2D shadowMap;uniform int useShadow,theme,hasAtlas,perfLevel,analysisColors;uniform sampler2D dataAtlas;uniform float invRes,sceneSpan;uniform vec2 atlasSize,tileSize;\n"
"float hash(vec2 q){return fract(sin(dot(q,vec2(127.1,311.7)))*43758.5453);}\n"
"float stroke(float d,float w){return 1.0-smoothstep(w,w+max(fwidth(d),.0001),abs(d));}\n"
"vec3 circuit(vec2 q){\n"
" vec2 id=floor(q),t=fract(q);if(hash(id)>.5)t.x=1.0-t.x;\n"
" float a=stroke(t.y-.18,.009)*step(t.x,.62)+stroke(t.x-.62,.009)*step(.18,t.y);\n"
" float b=stroke(t.y-.30,.006)*step(t.x,.49)+stroke(t.x-.49,.006)*step(.30,t.y);\n"
" float dotNode=1.0-smoothstep(.025,.045,length(t-vec2(.62,.18)));\n"
" vec3 trace=mix(vec3(.035,.50,1.0),vec3(.67,.10,1.0),step(.58,hash(id+4.0)));\n"
" return trace*(a*.93+b*.64+dotNode*.9);\n"
"}\n"
"vec3 palette(float h){\n"
" if(h<.15)return vec3(.025,.86,1.0);\n"
" if(h<.30)return vec3(1.0,.055,.32);\n"
" if(h<.44)return vec3(.94,.12,.84);\n"
" if(h<.58)return vec3(.99,.68,.12);\n"
" if(h<.71)return vec3(.25,1.0,.44);\n"
" if(h<.85)return vec3(.31,.35,1.0);\n"
" return vec3(.84,.92,1.0);\n"
"}\n"
"vec3 metadata(vec2 uvTile,vec2 local){\n"
" if(hasAtlas==0||any(lessThan(local,vec2(0)))||any(greaterThan(local,vec2(1))))return vec3(0);\n"
" float index=uvTile.y*32.0+mod(uvTile.x,64.0);\n"
" float cols=floor(atlasSize.x/tileSize.x);\n"
" vec2 tile=vec2(mod(index,cols),floor(index/cols));\n"
" vec2 texel=tile*tileSize+vec2(.5)+local*(tileSize-1.0);\n"
" return texture(dataAtlas,vec2(texel.x/atlasSize.x,1.0-texel.y/atlasSize.y)).rgb;\n"
"}\n"
"// A roof is mapped +X to the right and +Z downward when seen from +Z.\n"
"// Use a proper rotation (never a reflection) to face the camera quadrant.\n"
"vec2 roof_facing(vec2 f){\n"
" vec2 v=viewFrom.xz;\n"
" if(abs(v.x)>abs(v.y))return v.x>0.0?vec2(1.0-f.y,f.x):vec2(f.y,1.0-f.x);\n"
" return v.y<0.0?vec2(1.0)-f:f;\n"
"}\n"
"vec2 panel_uv(vec2 f,vec3 N,float margin){\n"
" // Radial plaques already have planar, inward-facing coordinates.\n"
" if(uv.x>=128.0)return f;\n"
" // Use derivatives of the original, continuous face coordinates to estimate\n"
" // world dimensions; rotate the roof only AFTER taking derivatives.\n"
" vec2 world=abs(N.y)>.5?p.xz:vec2(abs(N.x)>.5?p.z:p.x,p.y);\n"
" float fw=length(vec2(dFdx(world.x),dFdy(world.x)))/max(length(vec2(dFdx(f.x),dFdy(f.x))),.000001);\n"
" float fh=length(vec2(dFdx(world.y),dFdy(world.y)))/max(length(vec2(dFdx(f.y),dFdy(f.y))),.000001);\n"
" if(N.y>.5){f=roof_facing(f);if(abs(viewFrom.x)>abs(viewFrom.z)){float tmp=fw;fw=fh;fh=tmp;}}\n"
" float aspect=fw/max(fh,.001),ideal=tileSize.x/tileSize.y;\n"
" vec2 area=vec2(1.0-2.0*margin);\n"
" if(aspect>ideal)area.x*=ideal/aspect;else area.y*=aspect/ideal;\n"
" return (f-.5)/max(area,vec2(.001))+.5;\n"
"}\n"
"// Surface-mounted plaque: shares the metadata atlas and outward-facing UVs\n"
"// with Data City and Cyberpunk. Nothing is drawn in screen space.\n"
"vec3 plaque(vec3 rgb,vec3 N,vec2 f,vec3 tint,float lighting){\n"
" if(hasAtlas==0||uv.x<0.0||N.y<-.5)return rgb;\n"
" vec2 q=panel_uv(f,N,.055);\n"
" if(any(lessThan(q,vec2(0)))||any(greaterThan(q,vec2(1))))return rgb;\n"
" vec3 mask=metadata(floor(uv/2.0),q);\n"
" float letters=smoothstep(.12,.76,mask.r),secondary=smoothstep(.12,.76,mask.g);\n"
" float border=mask.b;\n"
" if(theme==0){\n"
"   // Matte, contrast-rich inset plate shaded with the building.\n"
"   vec3 plate=mix(vec3(.045,.065,.083),vec3(.10,.14,.18),border);\n"
"   plate=mix(plate,vec3(.91,.96,1.0),letters);\n"
"   plate=mix(plate,vec3(.66,.85,.93),secondary);\n"
"   return plate*clamp(lighting,.68,1.0);\n"
" }\n"
" // Neon Grid: restrained cyan/amber electronic panel.\n"
" vec3 plate=vec3(.003,.012,.025)+tint*(.045+.55*border);\n"
" plate+=mix(tint,vec3(.89,.98,1.0),.60)*letters+tint*secondary*.83;\n"
" return plate;\n"
"}\n"
"vec3 cyberpunk(vec3 N,vec2 f,bool ground,bool mapped,float rim){\n"
" vec3 tint=analysisColors!=0?c.rgb:palette(c.a),dark=vec3(.024,.031,.046);\n"
" float seed=c.a*255.0;\n"
" float nd=max(dot(N,normalize(vec3(.3,.8,-.5))),0.0);\n"
" if(ground){\n"
"   // Stylized wet asphalt: broad, broken neon light streaks, not ray traced reflections.\n"
"   vec2 q=p.xz;vec2 cell=floor(q/4.0);float noise=perfLevel==2?0.5:hash(floor(q*41.0));\n"
"   vec3 col=palette(hash(cell));\n"
"   vec2 a=fract(q/4.0)-.5;\n"
"   vec2 sight=eye.xz-q;vec2 V=sight/max(length(sight),.001);\n"
"   float across=abs(dot(a,vec2(V.y,-V.x)));\n"
"   float along=abs(dot(a,V));\n"
"   float wet=exp(-across*17.0)*exp(-along*2.8)*(.32+.68*hash(floor(q*vec2(6.0,19.0))));\n"
"   float grazing=pow(1.0-clamp(abs(normalize(eye-p).y),0.0,1.0),2.0);\n"
"   float seam=stroke(min(abs(a.x),abs(a.y)),.003)*.035;\n"
"   return vec3(.018,.023,.034)+noise*.015+col*wet*(.12+.37*grazing)+seam;\n"
" }\n"
" vec3 rgb=dark*(.50+.65*nd)+tint*.024;\n"
" // No decorative windows or random floor lights. Only data signs and\n"
" // restrained outlines on the dark architecture.\n"
" rgb+=tint*rim*.58;\n"
" if(mapped&&hasAtlas!=0&&N.y>-.5){\n"
"   vec2 signUV=panel_uv(f,N,.045);\n"
"   if(all(greaterThanEqual(signUV,vec2(0)))&&all(lessThanEqual(signUV,vec2(1)))){\n"
"     vec2 dd=min(signUV,1.0-signUV);\n"
"     float border=1.0-smoothstep(.008,.018,min(dd.x,dd.y));\n"
"     vec3 m=metadata(floor(uv/2.0),signUV);\n"
"     float letters=smoothstep(.12,.76,m.r),secondary=smoothstep(.12,.76,m.g);\n"
"     rgb=rgb*.30+tint*.055+tint*(border*.80+m.b*.55)+mix(tint,vec3(.96,.98,1.0),.64)*letters+mix(tint,vec3(1.0,.91,.72),.60)*secondary*.90;\n"
"   }\n"
" }\n"
"\n"
" return rgb;\n"
"}\n"
"vec3 neon(vec3 N){\n"
" bool ground=uv.x< -1.0&&uv.x>=-2.0;bool mapped=uv.x>=0.0;\n"
" vec2 f=mapped?uv-2.0*floor(uv/2.0):vec2(uv.x< -2.0?uv.x+4.0:uv.x+2.0,uv.y);\n"
" vec2 d=min(f,1.0-f);\n"
" float edge=min(d.x,d.y);\n"
" float aa=max(max(fwidth(f.x),fwidth(f.y)),.00001);\n"
" float rim=1.0-smoothstep(aa*.6,aa*2.0,edge);\n"
" float halo=exp(-max(edge,0.0)/max(aa*4.0,.002));\n"
" if(theme==3)return cyberpunk(N,f,ground,mapped,rim);\n"
" vec3 cyan=vec3(.055,.83,1.0),ice=vec3(.55,.92,1.0);\n"
" float warm=clamp((c.r-c.b+.12)*1.3,0.0,1.0);\n"
" vec3 tint=mix(cyan,theme==1?vec3(1.0,.42,.085):ice,warm);\n"
" tint=mix(tint,vec3(.26,1.0,.57),clamp((c.g-max(c.r,c.b))*2.0,0.0,1.0));\n"
" if(c.r>.65&&c.g<.45&&c.b<.45)tint=vec3(1.0,.15,.26);\n"
" if(analysisColors!=0&&!ground)tint=c.rgb;\n"
" vec3 rgb=vec3(.003,.010,.023)+tint*.045*(.65+.35*abs(N.z));\n"
" if(N.y>.5){\n"
"   if(theme==1){vec2 q=p.xz/2.0,dd=min(fract(q),1.0-fract(q));float g=max(stroke(dd.x,.007),stroke(dd.y,.007));rgb+=cyan*g*.23;}\n"
"   else {rgb+=circuit(p.xz/3.6)*.84;vec2 q=p.xz/8.0;vec2 d=min(fract(q),1.0-fract(q));rgb+=vec3(.25,.12,.95)*max(stroke(d.x,.006),stroke(d.y,.006))*.42;}\n"
"   if(ground)return rgb;\n"
" }else if(theme==1){\n"
"   float h=abs(N.x)>.5?p.z:p.x;\n"
"   float a=stroke(fract(p.y*.38)-.06,.007);\n"
"   float b=stroke(fract(h*.32)-.5,.004);\n"
"   rgb+=tint*(a*.34+b*.12);\n"
" }\n"
" if(theme==2&&mapped&&hasAtlas!=0&&N.y>-.5){\n"
"    // UV encodes the integer atlas tile and local face position. Each\n"
"    // panel shows actual scanned metadata; blank pixels stay blank.\n"
"    vec2 tile=floor(uv/2.0);\n"
"    vec2 local=f;\n"
"    // Allocate larger physical panels with fewer repeats, preserving readable proportions.\n"
"    if(N.y>.5){local=panel_uv(f,N,.045);}\n"
"    else {\n"
"      float horizontal=abs(N.x)>.5?p.z:p.x;\n"
"      float fw=length(vec2(dFdx(horizontal),dFdy(horizontal)))/max(length(vec2(dFdx(f.x),dFdy(f.x))),.000001);\n"
"      float fh=length(vec2(dFdx(p.y),dFdy(p.y)))/max(length(vec2(dFdx(f.y),dFdy(f.y))),.000001);\n"
"      float cols=clamp(floor(fw/7.0+.5),1.0,3.0);\n"
"      float rows=clamp(floor(fh/max(fw/cols*.55,2.7)+.5),1.0,5.0);\n"
"      vec2 cell=fract(f*vec2(cols,rows));\n"
"      // Keep glyphs from being stretched on exceptionally wide or tall faces.\n"
"      float aspect=(fw/cols)/max(fh/rows,.001);\n"
"      float ideal=tileSize.x/tileSize.y;\n"
"      vec2 area=vec2(.94,.94);\n"
"      if(aspect>ideal)area.x*=ideal/aspect;else area.y*=aspect/ideal;\n"
"      local=(cell-.5)/max(area,vec2(.001))+.5;\n"
"    }\n"
"    vec3 mask=metadata(tile,local);\n"
"    // Crisp neutral lettering, cyan metadata and restrained panel borders.\n"
"    float glyph=smoothstep(.12,.78,mask.r);\n"
"    rgb+=vec3(.90,.97,1.0)*glyph+vec3(.28,.84,1.0)*smoothstep(.10,.75,mask.g)*.91+vec3(.15,.35,.72)*mask.b*.55;\n"
"\n"
" }\n"
" if(theme==1&&mapped)rgb=plaque(rgb,N,f,tint,1.0);\n"
" rgb+=tint*(rim*.88+halo*(theme==2?.065:.19));\n"
" return rgb;\n"
"}\n"
"void main(){if(uv.x>=128.0&&hasAtlas==0)discard;vec3 N=normalize(n);if(theme!=0){vec3 rgb=neon(N);float fog=smoothstep(sceneSpan*.7,sceneSpan*3.5,length(eye-p))*.75;finalColor=vec4(mix(rgb,theme==3?vec3(.015,.022,.038):vec3(.002,.005,.013),theme==3?fog*.70:fog),1.0);return;}vec3 L=normalize(-lightDir);float nd=max(dot(N,L),0.0);float vis=1.0;\n"
"if(useShadow!=0){vec4 q=lightVP*vec4(p,1.0);vec3 s=q.xyz/q.w*.5+.5;if(all(greaterThanEqual(s,vec3(0.0)))&&all(lessThanEqual(s,vec3(1.0)))){float b=max(.00018*(1.0-nd),.000045);float z=0.0;if(perfLevel==0){for(int i=-1;i<=1;i++)for(int j=-1;j<=1;j++)z+=s.z-b<=texture(shadowMap,s.xy+vec2(i,j)*invRes).r?1.0:0.0;vis=z/9.0;}else{for(int i=0;i<2;i++)for(int j=0;j<2;j++)z+=s.z-b<=texture(shadowMap,s.xy+(vec2(i,j)-.5)*invRes).r?1.0:0.0;vis=z*.25;}}}\n"
"float ambient=.34+.18*(N.y*.5+.5);vec3 V=normalize(eye-p);vec3 H=normalize(L+V);float spec=pow(max(dot(N,H),0.0),32.0)*nd*.13*vis;vec3 rgb=c.rgb*(ambient+.64*nd*vis)+vec3(spec);if(uv.x>=0.0)rgb=plaque(rgb,N,uv-2.0*floor(uv/2.0),vec3(0),ambient+.64*nd*vis);float fog=smoothstep(sceneSpan*1.0,sceneSpan*4.0,length(eye-p))*.42;finalColor=vec4(mix(rgb,vec3(.055,.080,.115),fog),c.a);}\n"
"";
static const char *post_fs =
"#version 330\n"
"in vec2 fragTexCoord;in vec4 fragColor;out vec4 finalColor;\n"
"uniform sampler2D texture0;uniform vec2 invSize;uniform float glowStrength;\n"
"vec3 glow(vec2 uv){vec3 c=texture(texture0,uv).rgb;return c* smoothstep(.40,.83,max(c.r,max(c.g,c.b)));}\n"
"void main(){vec2 u=fragTexCoord;vec3 c=texture(texture0,u).rgb;vec3 b=vec3(0);\n"
" b=(glow(u+vec2(3.0,0)*invSize)+glow(u-vec2(3.0,0)*invSize)+glow(u+vec2(0,3.0)*invSize)+glow(u-vec2(0,3.0)*invSize))*.20;\n"
" finalColor=vec4(min(c+b*glowStrength,vec3(1.0)),1.0)*fragColor;}\n"
"";
static Shader shader,post_shader;static int theme_id,theme_loc,atlas_loc,atlas_flag_loc,post_size_loc,post_strength_loc,atlas_size_loc,tile_size_loc,view_from_loc,perf_loc;
static RenderTexture2D atlas;static int atlas_dirty,atlas_ready;static const Scan *data_scan;static Font data_font;static int *tiles;static int tile_count;static int tile_nodes[2048];static int tile_w=128,tile_h=64,atlas_cols=32;
static float tile_u,tile_v;
static Material lit,plain;static Mesh mesh;static RenderTexture2D sm;
static int animating,signs_visible=1,perf_level=0;
static RenderTexture2D bloom_cache;static int bloom_valid;static unsigned revision;
static int have_mesh,have_shader,shadow_dirty=1,quality=2048,shadow_ok,eye_loc,light_loc,vp_loc,use_loc,map_loc,res_loc,span_loc;
static Matrix light_vp;
static Vector3 light_dir={-.48f,-.88f,.52f},center;
static float span=40;
static void free_shadow(void){if(sm.id)rlUnloadFramebuffer(sm.id);memset(&sm,0,sizeof sm);shadow_ok=0;}
static void make_shadow(void){free_shadow();if(!quality||!have_shader)return;
sm.id=rlLoadFramebuffer();if(!sm.id)return;sm.texture.width=sm.texture.height=quality;
rlEnableFramebuffer(sm.id);sm.depth.id=rlLoadTextureDepth(quality,quality,false);sm.depth.width=sm.depth.height=quality;sm.depth.mipmaps=1;
if(sm.depth.id)rlFramebufferAttach(sm.id,sm.depth.id,RL_ATTACHMENT_DEPTH,RL_ATTACHMENT_TEXTURE2D,0);
shadow_ok=sm.depth.id&&rlFramebufferComplete(sm.id);rlDisableFramebuffer();if(!shadow_ok)free_shadow();}
int renderer_init(void){light_dir=Vector3Normalize(light_dir);shader=LoadShaderFromMemory(vs,fs);have_shader=shader.id!=0&&shader.id!=rlGetShaderIdDefault();
plain=LoadMaterialDefault();lit=LoadMaterialDefault();if(have_shader){lit.shader=shader;eye_loc=GetShaderLocation(shader,"eye");light_loc=GetShaderLocation(shader,"lightDir");vp_loc=GetShaderLocation(shader,"lightVP");use_loc=GetShaderLocation(shader,"useShadow");map_loc=GetShaderLocation(shader,"shadowMap");res_loc=GetShaderLocation(shader,"invRes");span_loc=GetShaderLocation(shader,"sceneSpan");theme_loc=GetShaderLocation(shader,"theme");atlas_loc=GetShaderLocation(shader,"dataAtlas");atlas_flag_loc=GetShaderLocation(shader,"hasAtlas");atlas_size_loc=GetShaderLocation(shader,"atlasSize");tile_size_loc=GetShaderLocation(shader,"tileSize");view_from_loc=GetShaderLocation(shader,"viewFrom");perf_loc=GetShaderLocation(shader,"perfLevel");SetShaderValue(shader,light_loc,&light_dir,SHADER_UNIFORM_VEC3);}
post_shader=LoadShaderFromMemory(NULL,post_fs);if(post_shader.id!=rlGetShaderIdDefault()&&post_shader.id){post_size_loc=GetShaderLocation(post_shader,"invSize");post_strength_loc=GetShaderLocation(post_shader,"glowStrength");}make_shadow();return have_shader;}
void renderer_animation(int enabled){if(animating&&!enabled)shadow_dirty=1;animating=enabled;}
unsigned renderer_revision(void){return revision;}
int renderer_has_shader(void){return have_shader;}
int renderer_has_shadow(void){return shadow_ok;}
void renderer_shadows(int q){if(q==quality)return;revision++;quality=q;make_shadow();shadow_dirty=1;}
static void vert(int *at,Vector3 v,Vector3 n,Color c,float u,float t){int i=(*at)++;mesh.vertices[3*i]=v.x;mesh.vertices[3*i+1]=v.y;mesh.vertices[3*i+2]=v.z;mesh.normals[3*i]=n.x;mesh.normals[3*i+1]=n.y;mesh.normals[3*i+2]=n.z;mesh.colors[4*i]=c.r;mesh.colors[4*i+1]=c.g;mesh.colors[4*i+2]=c.b;mesh.colors[4*i+3]=c.a;mesh.texcoords[2*i]=tile_u+u;mesh.texcoords[2*i+1]=tile_v+t;}
static void face(int *i,Vector3 a,Vector3 b,Vector3 c,Vector3 d,Vector3 n,Color col){
if(!have_shader){float k=.48f+.52f*fmaxf(0,Vector3DotProduct(n,Vector3Negate(light_dir)));col=(Color){(unsigned char)(col.r*k),(unsigned char)(col.g*k),(unsigned char)(col.b*k),255};}
Vector3 v[4]={a,b,c,d};float u[4],t[4],lo=1e30f,hi=-1e30f,top=1e30f,bottom=-1e30f;
for(int k=0;k<4;k++){face_axes(n.x,n.y,n.z,v[k].x,v[k].y,v[k].z,&u[k],&t[k]);lo=fminf(lo,u[k]);hi=fmaxf(hi,u[k]);top=fminf(top,t[k]);bottom=fmaxf(bottom,t[k]);}
int order[]={0,1,2,0,2,3};for(int k=0;k<6;k++){int z=order[k];vert(i,v[z],n,col,(u[z]-lo)/fmaxf(.00001f,hi-lo),(t[z]-top)/fmaxf(.00001f,bottom-top));}}
static void cube(int *i,const Block*b,Color col){if(theme_id==3&&b->node>=0&&data_scan&&b->node<data_scan->count){col.a=path_color_key(data_scan->nodes[b->node].path);}int tile=b->node>=0&&data_scan&&tiles&&b->node<data_scan->count?tiles[b->node]:-1;tile_u=tile>=0?(float)((tile%32)*2):-4.f;tile_v=tile>=0?(float)((tile/32)*2):0;float x=b->x-b->w/2,X=b->x+b->w/2,y=b->y-b->h/2,Y=b->y+b->h/2,z=b->z-b->d/2,Z=b->z+b->d/2;
if(b->segments){
 float sign_u=tile_u,sign_v=tile_v;
 for(int s=0;s<b->segments;s++){PolarPoint q[4];radial_quad(b,s,q);Vector3 low[4],high[4];
  for(int k=0;k<4;k++){low[k]=(Vector3){q[k].x,y,q[k].z};high[k]=(Vector3){q[k].x,Y,q[k].z};}
  tile_u=-4.f;tile_v=0;
  face(i,high[0],high[3],high[2],high[1],(Vector3){0,1,0},col);
  tile_u=sign_u;tile_v=sign_v;
  face(i,low[0],low[1],low[2],low[3],(Vector3){0,-1,0},col);
  for(int k=0;k<4;k++){int j=(k+1)%4;Vector3 n=Vector3Normalize((Vector3){q[j].z-q[k].z,0,q[k].x-q[j].x});
   if((k==0&&s>0)||(k==2&&s+1<b->segments)||(b->inner==0&&k==3))face(i,low[k],low[k],low[k],low[k],n,col);
   else face(i,low[k],high[k],high[j],low[j],n,col);
  }
 }/* One fixed plaque per sector, not one per roof facet. */
 PolarPoint q[4];radial_label_quad(b,q);const int order[6]={0,1,2,0,2,3};
 const float u[4]={0,0,1,1},v[4]={0,1,1,0};
 tile_u=tile>=0?sign_u+128.f:-4.f;tile_v=sign_v;
 for(int k=0;k<6;k++){int j=tile>=0&&have_shader?order[k]:0;vert(i,(Vector3){q[j].x,Y+.006f,q[j].z},(Vector3){0,1,0},col,u[j],v[j]);}
 return;
}
Vector3 a={x,y,z},bb={X,y,z},c={X,y,Z},d={x,y,Z},e={x,Y,z},f={X,Y,z},g={X,Y,Z},h={x,Y,Z};
face(i,e,h,g,f,(Vector3){0,1,0},col);face(i,a,bb,c,d,(Vector3){0,-1,0},col);
face(i,a,e,f,bb,(Vector3){0,0,-1},col);face(i,d,c,g,h,(Vector3){0,0,1},col);
face(i,a,d,h,e,(Vector3){-1,0,0},col);face(i,bb,f,g,c,(Vector3){1,0,0},col);}
void renderer_rebuild(const Block*b,int n,SceneColor color,float xmin,float xmax,float zmin,float zmax){revision++;
int vertices=6;for(int i=0;i<n;i++)vertices+=b[i].segments?36*b[i].segments+6:36;int reuse=have_mesh&&mesh.vertexCount==vertices;if(!reuse){if(have_mesh){UnloadMesh(mesh);have_mesh=0;}memset(&mesh,0,sizeof mesh);}
center=(Vector3){(xmin+xmax)/2,0,(zmin+zmax)/2};span=fmaxf(12,fmaxf(xmax-xmin,zmax-zmin));float max_y=0;for(int i=0;i<n;i++)max_y=fmaxf(max_y,b[i].y+b[i].h/2);span=fmaxf(span,max_y*1.5f);center.y=max_y*.25f;
if(!reuse){mesh.vertexCount=vertices;mesh.triangleCount=mesh.vertexCount/3;mesh.vertices=MemAlloc(mesh.vertexCount*3*sizeof(float));mesh.normals=MemAlloc(mesh.vertexCount*3*sizeof(float));mesh.colors=MemAlloc(mesh.vertexCount*4);mesh.texcoords=MemAlloc(mesh.vertexCount*2*sizeof(float));}
if(!mesh.vertices||!mesh.normals||!mesh.colors||!mesh.texcoords){if(mesh.vertices)MemFree(mesh.vertices);if(mesh.normals)MemFree(mesh.normals);if(mesh.colors)MemFree(mesh.colors);if(mesh.texcoords)MemFree(mesh.texcoords);memset(&mesh,0,sizeof mesh);return;}
int at=0;tile_u=-2;tile_v=0;float r=span*.67f,y=-.025f;face(&at,(Vector3){center.x-r,y,center.z-r},(Vector3){center.x-r,y,center.z+r},(Vector3){center.x+r,y,center.z+r},(Vector3){center.x+r,y,center.z-r},(Vector3){0,1,0},(Color){41,52,66,255});
for(int i=0;i<n;i++)cube(&at,&b[i],color(b[i].node));if(reuse){UpdateMeshBuffer(mesh,0,mesh.vertices,mesh.vertexCount*3*sizeof(float),0);UpdateMeshBuffer(mesh,1,mesh.texcoords,mesh.vertexCount*2*sizeof(float),0);UpdateMeshBuffer(mesh,2,mesh.normals,mesh.vertexCount*3*sizeof(float),0);UpdateMeshBuffer(mesh,3,mesh.colors,mesh.vertexCount*4,0);}else UploadMesh(&mesh,true);have_mesh=1;shadow_dirty=1;}
void renderer_performance(int level){if(perf_level!=level){perf_level=level;bloom_valid=0;revision++;}}
void renderer_signs(int enabled){enabled=!!enabled;if(signs_visible!=enabled){signs_visible=enabled;revision++;}}
static int analysis_colors;
void renderer_analysis(int enabled){enabled=!!enabled;if(enabled!=analysis_colors){analysis_colors=enabled;revision++;}}
void renderer_theme(int id){if(id<0||id>3)id=0;if(theme_id!=id){theme_id=id;revision++;shadow_dirty=1;}}
void renderer_data(const Scan*s,const Block*b,int n,Font f){
/* Avoid regenerating all metadata textures on color-only changes or when highlights expire. */
if(s&&s==data_scan&&tiles&&data_font.texture.id==f.texture.id&&n==tile_count){int same=1;for(int i=0;i<n;i++)if(tile_nodes[i]!=b[i].node){same=0;break;}if(same)return;}
free(tiles);tiles=NULL;data_scan=s;data_font=f;tile_count=0;atlas_dirty=1;atlas_ready=0;if(!s||!s->count)return;
tiles=malloc((size_t)s->count*sizeof(int));if(!tiles)return;for(int i=0;i<s->count;i++)tiles[i]=-1;
for(int i=0;i<n&&tile_count<2048;i++){int node=b[i].node;if(node>=0&&node<s->count&&tiles[node]<0){tiles[node]=tile_count;tile_nodes[tile_count++]=node;}}}
static void atlas_text(const char*s,int x,int y,int max,float size,Color ink){char line[1024];snprintf(line,sizeof line,"%s",s);for(char*p=line;*p;p++)if((unsigned char)*p<32)*p=' ';
size_t n=strlen(line);int clipped=0;float ell=MeasureTextEx(data_font,"...",size,.25f).x;while(n&&MeasureTextEx(data_font,line,size,.25f).x>max-(clipped?ell:0)){clipped=1;do{n--;}while(n&&((unsigned char)line[n]&0xc0)==0x80);line[n]=0;}
if(clipped&&n+3<sizeof line)strcat(line,"...");DrawTextEx(data_font,line,(Vector2){(float)x,(float)y},size,.25f,ink);}
static int allocate_atlas(int tw,int th){
int cols=(int)ceilf(sqrtf((float)tile_count*th/tw));if(cols<1)cols=1;if(cols>4096/tw)cols=4096/tw;int rows=(tile_count+cols-1)/cols,h=rows*th,w=cols*tw;
if(h>8192||h<1)return 0;
if(atlas.id&&(atlas.texture.width!=w||atlas.texture.height!=h)){UnloadRenderTexture(atlas);atlas=(RenderTexture2D){0};}
if(!atlas.id)atlas=LoadRenderTexture(w,h);
if(!atlas.id)return 0;
tile_w=tw;tile_h=th;atlas_cols=cols;SetTextureFilter(atlas.texture,TEXTURE_FILTER_BILINEAR);return 1;}
static void prepare_atlas(void){if(!atlas_dirty||!signs_visible)return;atlas_dirty=0;atlas_ready=0;if(!data_scan||!tile_count)return;
/* Higher resolution for ordinary scenes; bounded compact fallback for large scenes or older GPUs. */
int ok=0;if(tile_count<=1024)ok=allocate_atlas(256,128);
if(!ok)ok=allocate_atlas(192,88);
if(!ok)ok=allocate_atlas(128,64);
if(!ok)return;
BeginTextureMode(atlas);ClearBackground(BLACK);
float scale=tile_h/64.f,head=12.6f*scale,body=10.9f*scale;int margin=(int)(5*scale);
for(int i=0;i<tile_count;i++){Node*v=&data_scan->nodes[tile_nodes[i]];int x=(i%atlas_cols)*tile_w,y=(i/atlas_cols)*tile_h;char buf[128],sz[40];size_text(v->size,sz,sizeof sz);
int width=tile_w-2*margin;
DrawRectangleLines(x+2,y+2,tile_w-4,tile_h-4,(Color){0,0,90,255});
atlas_text(v->name,x+margin,y+(int)(2*scale),width,head,(Color){255,0,0,255});
DrawLine(x+margin,y+(int)(16*scale),x+tile_w-margin,y+(int)(16*scale),(Color){0,0,160,255});
snprintf(buf,sizeof buf,"%s %s%s",v->kind==F_DIR?"DIR":v->kind==FILE_NODE?"FILE":v->kind==LINK?"LINK":"OTHER",v->partial?">= ":"",sz);
atlas_text(buf,x+margin,y+(int)(18*scale),width,body,(Color){0,255,0,255});
if(v->kind==F_DIR){int ids[3],k=largest_children(data_scan,tile_nodes[i],ids,3);for(int z=0;z<k;z++){Node *child=&data_scan->nodes[ids[z]];char entry[1024],amount[48],size[40];size_text(child->size,size,sizeof size);snprintf(amount,sizeof amount,"%s%s",child->partial?">= ":"",size);snprintf(entry,sizeof entry,"%s%s",child->name,child->kind==F_DIR?"/":"");int yy=y+(int)((30+z*10.4f)*scale);int sw=(int)ceilf(MeasureTextEx(data_font,amount,body,.25f).x);int room=width-sw-(int)(4*scale);if(room>(int)(12*scale)){atlas_text(entry,x+margin,yy,room,body,(Color){255,0,0,255});atlas_text(amount,x+margin+width-sw,yy,sw+1,body,(Color){0,255,0,255});}else atlas_text(entry,x+margin,yy,width,body,(Color){255,0,0,255});}if(k==0)atlas_text(v->partial?"(scan incomplete)":"(no files/folders)",x+margin,y+(int)(30*scale),width,body,(Color){0,220,0,255});}
else if(v->parent>=0){atlas_text("PARENT",x+margin,y+(int)(30*scale),width,body,(Color){0,200,0,255});atlas_text(data_scan->nodes[v->parent].name,x+margin,y+(int)(42*scale),width,body,(Color){255,0,0,255});}
}
EndTextureMode();atlas_ready=1;}
int renderer_data_ready(void){return atlas_ready;}
int renderer_has_glow(void){return post_shader.id&&post_shader.id!=rlGetShaderIdDefault();}
void renderer_prepare(Camera3D camera){prepare_atlas();
(void)camera;if(!have_mesh)return;
rlSetClipPlanes(.05,fmaxf(1000,span*12));
if(have_shader&&shadow_ok&&shadow_dirty&&!animating&&theme_id==0){Camera3D sun={0};sun.target=center;sun.position=Vector3Subtract(center,Vector3Scale(light_dir,span*1.8f));sun.up=(Vector3){0,1,0};sun.fovy=span*2.1f;sun.projection=CAMERA_ORTHOGRAPHIC;
BeginTextureMode(sm);ClearBackground(WHITE);BeginMode3D(sun);Matrix view=rlGetMatrixModelview(),proj=rlGetMatrixProjection();DrawMesh(mesh,plain,MatrixIdentity());EndMode3D();EndTextureMode();light_vp=MatrixMultiply(view,proj);shadow_dirty=0;}
}
void renderer_draw(Camera3D camera){if(!have_mesh)return;
if(have_shader){int enabled=shadow_ok&&!animating&&theme_id==0;int has=signs_visible&&atlas_ready;float as[2]={atlas.texture.width?atlas.texture.width:1,atlas.texture.height?atlas.texture.height:1},ts[2]={(float)tile_w,(float)tile_h};SetShaderValue(shader,atlas_size_loc,as,SHADER_UNIFORM_VEC2);SetShaderValue(shader,tile_size_loc,ts,SHADER_UNIFORM_VEC2);SetShaderValue(shader,theme_loc,&theme_id,SHADER_UNIFORM_INT);SetShaderValue(shader,GetShaderLocation(shader,"analysisColors"),&analysis_colors,SHADER_UNIFORM_INT);SetShaderValue(shader,perf_loc,&perf_level,SHADER_UNIFORM_INT);SetShaderValue(shader,atlas_flag_loc,&has,SHADER_UNIFORM_INT);float inv=quality?1.f/quality:0;SetShaderValue(shader,eye_loc,&camera.position,SHADER_UNIFORM_VEC3);Vector3 from=Vector3Subtract(camera.position,camera.target);SetShaderValue(shader,view_from_loc,&from,SHADER_UNIFORM_VEC3);SetShaderValue(shader,use_loc,&enabled,SHADER_UNIFORM_INT);SetShaderValue(shader,res_loc,&inv,SHADER_UNIFORM_FLOAT);SetShaderValue(shader,span_loc,&span,SHADER_UNIFORM_FLOAT);SetShaderValueMatrix(shader,vp_loc,light_vp);
if(has){int slot=9;rlEnableShader(shader.id);rlActiveTextureSlot(slot);rlEnableTexture(atlas.texture.id);rlSetUniform(atlas_loc,&slot,SHADER_UNIFORM_INT,1);rlActiveTextureSlot(0);}if(enabled){int slot=10;rlEnableShader(shader.id);rlActiveTextureSlot(slot);rlEnableTexture(sm.depth.id);rlSetUniform(map_loc,&slot,SHADER_UNIFORM_INT,1);rlActiveTextureSlot(0);}}
rlSetClipPlanes(.05,fmaxf(1000,Vector3Distance(camera.position,center)+span*12));BeginMode3D(camera);DrawMesh(mesh,have_shader?lit:plain,MatrixIdentity());EndMode3D();}
/* Cache the entire post-processed viewport. An idle frame is one texture
 * blit, not a full-screen shader with repeated texture reads. */
void renderer_present(Texture2D tex,Rectangle src,Rectangle dest,int changed){
 int glow=theme_id&&perf_level<2&&post_shader.id&&post_shader.id!=rlGetShaderIdDefault();
 if(glow){
  if(!bloom_cache.id||bloom_cache.texture.width!=tex.width||bloom_cache.texture.height!=tex.height){
   if(bloom_cache.id)UnloadRenderTexture(bloom_cache);
   bloom_cache=LoadRenderTexture(tex.width,tex.height);bloom_valid=0;
   if(bloom_cache.id)SetTextureFilter(bloom_cache.texture,TEXTURE_FILTER_BILINEAR);
  }
  if(bloom_cache.id){
   if(changed||!bloom_valid){
    float inv[2]={1.f/tex.width,1.f/tex.height};
    float strength=theme_id==2?.16f:theme_id==3?.48f:1.f;
    SetShaderValue(post_shader,post_size_loc,inv,SHADER_UNIFORM_VEC2);SetShaderValue(post_shader,post_strength_loc,&strength,SHADER_UNIFORM_FLOAT);
    BeginTextureMode(bloom_cache);ClearBackground(BLACK);BeginShaderMode(post_shader);
    DrawTexturePro(tex,src,(Rectangle){0,0,tex.width,tex.height},(Vector2){0,0},0,WHITE);
    EndShaderMode();EndTextureMode();bloom_valid=1;
   }
   DrawTexturePro(bloom_cache.texture,(Rectangle){0,0,(float)tex.width,-(float)tex.height},dest,(Vector2){0,0},0,WHITE);return;
  }
 }
 bloom_valid=0;DrawTexturePro(tex,src,dest,(Vector2){0,0},0,WHITE);
}
void renderer_close(void){if(bloom_cache.id)UnloadRenderTexture(bloom_cache);free(tiles);if(atlas.id)UnloadRenderTexture(atlas);if(post_shader.id&&post_shader.id!=rlGetShaderIdDefault())UnloadShader(post_shader);if(have_mesh)UnloadMesh(mesh);free_shadow();if(have_shader){lit.shader=plain.shader;UnloadShader(shader);}UnloadMaterial(lit);UnloadMaterial(plain);}
