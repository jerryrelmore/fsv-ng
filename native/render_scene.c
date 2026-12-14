#include "render_scene.h"
#include "raymath.h"
#include "rlgl.h"
#include <math.h>
#include <string.h>

/* Directional shadow mapping follows the raylib 5.5 shadowmap example
 * by TheManTheMythTheGameDev, zlib/libpng license. The mesh, lighting
 * and cache implementation below are specific to FSV-NG. */
static const char *vs =
"#version 330\n"
"in vec3 vertexPosition;in vec3 vertexNormal;in vec4 vertexColor;\n"
"uniform mat4 mvp;out vec3 p;out vec3 n;out vec4 c;\n"
"void main(){p=vertexPosition;n=vertexNormal;c=vertexColor;gl_Position=mvp*vec4(p,1.0);}\n";
static const char *fs =
"#version 330\n"
"in vec3 p;in vec3 n;in vec4 c;out vec4 finalColor;\n"
"uniform vec3 eye,lightDir;uniform mat4 lightVP;uniform sampler2D shadowMap;uniform int useShadow;uniform float invRes,sceneSpan;\n"
"void main(){vec3 N=normalize(n);vec3 L=normalize(-lightDir);float nd=max(dot(N,L),0.0);float vis=1.0;\n"
"if(useShadow!=0){vec4 q=lightVP*vec4(p,1.0);vec3 s=q.xyz/q.w*.5+.5;"
"if(all(greaterThanEqual(s,vec3(0.0)))&&all(lessThanEqual(s,vec3(1.0)))){float b=max(.00018*(1.0-nd),.000045);float z=0.0;"
"for(int i=-1;i<=1;i++)for(int j=-1;j<=1;j++)z+=s.z-b<=texture(shadowMap,s.xy+vec2(i,j)*invRes).r?1.0:0.0;vis=z/9.0;}}\n"
"float ambient=.34+.18*(N.y*.5+.5);vec3 V=normalize(eye-p);vec3 H=normalize(L+V);"
"float spec=pow(max(dot(N,H),0.0),32.0)*nd*.13*vis;"
"vec3 rgb=c.rgb*(ambient+.64*nd*vis)+vec3(spec);"
"float fog=smoothstep(sceneSpan*1.0,sceneSpan*4.0,length(eye-p))*.42;"
"finalColor=vec4(mix(rgb,vec3(.055,.080,.115),fog),c.a);}\n";
static Shader shader;static Material lit,plain;static Mesh mesh;static RenderTexture2D sm;
static int animating;static unsigned revision;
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
plain=LoadMaterialDefault();lit=LoadMaterialDefault();if(have_shader){lit.shader=shader;eye_loc=GetShaderLocation(shader,"eye");light_loc=GetShaderLocation(shader,"lightDir");vp_loc=GetShaderLocation(shader,"lightVP");use_loc=GetShaderLocation(shader,"useShadow");map_loc=GetShaderLocation(shader,"shadowMap");res_loc=GetShaderLocation(shader,"invRes");span_loc=GetShaderLocation(shader,"sceneSpan");SetShaderValue(shader,light_loc,&light_dir,SHADER_UNIFORM_VEC3);}
make_shadow();return have_shader;}
void renderer_animation(int enabled){if(animating&&!enabled)shadow_dirty=1;animating=enabled;}
unsigned renderer_revision(void){return revision;}
int renderer_has_shader(void){return have_shader;}
int renderer_has_shadow(void){return shadow_ok;}
void renderer_shadows(int q){if(q==quality)return;revision++;quality=q;make_shadow();shadow_dirty=1;}
static void vert(int *at,Vector3 v,Vector3 n,Color c){int i=(*at)++;mesh.vertices[3*i]=v.x;mesh.vertices[3*i+1]=v.y;mesh.vertices[3*i+2]=v.z;mesh.normals[3*i]=n.x;mesh.normals[3*i+1]=n.y;mesh.normals[3*i+2]=n.z;mesh.colors[4*i]=c.r;mesh.colors[4*i+1]=c.g;mesh.colors[4*i+2]=c.b;mesh.colors[4*i+3]=255;}
static void face(int *i,Vector3 a,Vector3 b,Vector3 c,Vector3 d,Vector3 n,Color col){if(!have_shader){float k=.48f+.52f*fmaxf(0,Vector3DotProduct(n,Vector3Negate(light_dir)));col=(Color){(unsigned char)(col.r*k),(unsigned char)(col.g*k),(unsigned char)(col.b*k),255};}vert(i,a,n,col);vert(i,b,n,col);vert(i,c,n,col);vert(i,a,n,col);vert(i,c,n,col);vert(i,d,n,col);}
static void cube(int *i,const Block*b,Color col){float x=b->x-b->w/2,X=b->x+b->w/2,y=b->y-b->h/2,Y=b->y+b->h/2,z=b->z-b->d/2,Z=b->z+b->d/2;
Vector3 a={x,y,z},bb={X,y,z},c={X,y,Z},d={x,y,Z},e={x,Y,z},f={X,Y,z},g={X,Y,Z},h={x,Y,Z};
face(i,e,h,g,f,(Vector3){0,1,0},col);face(i,a,bb,c,d,(Vector3){0,-1,0},col);
face(i,a,e,f,bb,(Vector3){0,0,-1},col);face(i,d,c,g,h,(Vector3){0,0,1},col);
face(i,a,d,h,e,(Vector3){-1,0,0},col);face(i,bb,f,g,c,(Vector3){1,0,0},col);}
void renderer_rebuild(const Block*b,int n,SceneColor color,float xmin,float xmax,float zmin,float zmax){revision++;
int reuse=have_mesh&&mesh.vertexCount==n*36+6;if(!reuse){if(have_mesh){UnloadMesh(mesh);have_mesh=0;}memset(&mesh,0,sizeof mesh);}
center=(Vector3){(xmin+xmax)/2,0,(zmin+zmax)/2};span=fmaxf(12,fmaxf(xmax-xmin,zmax-zmin));float max_y=0;for(int i=0;i<n;i++)max_y=fmaxf(max_y,b[i].y+b[i].h/2);span=fmaxf(span,max_y*1.5f);center.y=max_y*.25f;
if(!reuse){mesh.vertexCount=n*36+6;mesh.triangleCount=mesh.vertexCount/3;mesh.vertices=MemAlloc(mesh.vertexCount*3*sizeof(float));mesh.normals=MemAlloc(mesh.vertexCount*3*sizeof(float));mesh.colors=MemAlloc(mesh.vertexCount*4);}
if(!mesh.vertices||!mesh.normals||!mesh.colors){if(mesh.vertices)MemFree(mesh.vertices);if(mesh.normals)MemFree(mesh.normals);if(mesh.colors)MemFree(mesh.colors);memset(&mesh,0,sizeof mesh);return;}
int at=0;float r=span*.67f,y=-.025f;face(&at,(Vector3){center.x-r,y,center.z-r},(Vector3){center.x-r,y,center.z+r},(Vector3){center.x+r,y,center.z+r},(Vector3){center.x+r,y,center.z-r},(Vector3){0,1,0},(Color){41,52,66,255});
for(int i=0;i<n;i++)cube(&at,&b[i],color(b[i].node));if(reuse){UpdateMeshBuffer(mesh,0,mesh.vertices,mesh.vertexCount*3*sizeof(float),0);UpdateMeshBuffer(mesh,2,mesh.normals,mesh.vertexCount*3*sizeof(float),0);UpdateMeshBuffer(mesh,3,mesh.colors,mesh.vertexCount*4,0);}else UploadMesh(&mesh,true);have_mesh=1;shadow_dirty=1;}
void renderer_prepare(Camera3D camera){
(void)camera;if(!have_mesh)return;
rlSetClipPlanes(.05,fmaxf(1000,span*12));
if(have_shader&&shadow_ok&&shadow_dirty&&!animating){Camera3D sun={0};sun.target=center;sun.position=Vector3Subtract(center,Vector3Scale(light_dir,span*1.8f));sun.up=(Vector3){0,1,0};sun.fovy=span*2.1f;sun.projection=CAMERA_ORTHOGRAPHIC;
BeginTextureMode(sm);ClearBackground(WHITE);BeginMode3D(sun);Matrix view=rlGetMatrixModelview(),proj=rlGetMatrixProjection();DrawMesh(mesh,plain,MatrixIdentity());EndMode3D();EndTextureMode();light_vp=MatrixMultiply(view,proj);shadow_dirty=0;}
}
void renderer_draw(Camera3D camera){if(!have_mesh)return;
if(have_shader){int enabled=shadow_ok&&!animating;float inv=quality?1.f/quality:0;SetShaderValue(shader,eye_loc,&camera.position,SHADER_UNIFORM_VEC3);SetShaderValue(shader,use_loc,&enabled,SHADER_UNIFORM_INT);SetShaderValue(shader,res_loc,&inv,SHADER_UNIFORM_FLOAT);SetShaderValue(shader,span_loc,&span,SHADER_UNIFORM_FLOAT);SetShaderValueMatrix(shader,vp_loc,light_vp);
if(enabled){int slot=10;rlEnableShader(shader.id);rlActiveTextureSlot(slot);rlEnableTexture(sm.depth.id);rlSetUniform(map_loc,&slot,SHADER_UNIFORM_INT,1);rlActiveTextureSlot(0);}}
BeginMode3D(camera);DrawMesh(mesh,have_shader?lit:plain,MatrixIdentity());EndMode3D();}
void renderer_close(void){if(have_mesh)UnloadMesh(mesh);free_shadow();if(have_shader){lit.shader=plain.shader;UnloadShader(shader);}UnloadMaterial(lit);UnloadMaterial(plain);}
