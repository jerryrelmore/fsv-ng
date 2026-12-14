#!/usr/bin/env python3
"""Optional Linux/Mesa headless shader compile/link test; no Qt or ModernGL needed."""
import ast, ctypes as C, os
from pathlib import Path
os.environ.setdefault('EGL_PLATFORM','surfaceless')
egl=C.CDLL('libEGL.so.1'); gl=C.CDLL('libGL.so.1')
P=C.c_void_p; I=C.c_int; U=C.c_uint; S=C.c_char_p

def fn(lib,name,ret,*args):
    f=getattr(lib,name);f.restype=ret;f.argtypes=args;return f

def ints(*values):return (I*len(values))(*values)
get=fn(egl,'eglGetDisplay',P,P);init=fn(egl,'eglInitialize',U,P,C.POINTER(I),C.POINTER(I));bind=fn(egl,'eglBindAPI',U,U);choose=fn(egl,'eglChooseConfig',U,P,C.POINTER(I),C.POINTER(P),I,C.POINTER(I));surface=fn(egl,'eglCreatePbufferSurface',P,P,P,C.POINTER(I));context=fn(egl,'eglCreateContext',P,P,P,P,C.POINTER(I));make=fn(egl,'eglMakeCurrent',U,P,P,P,P)
d=get(None);major=I();minor=I();assert d and init(d,C.byref(major),C.byref(minor)), 'EGL initialization failed';assert bind(0x30A2)
cfg=P();n=I();assert choose(d,ints(0x3033,1,0x3040,8,0x3025,24,0x3038),C.byref(cfg),1,C.byref(n)) and n.value
s=surface(d,cfg,ints(0x3057,16,0x3056,16,0x3038));c=context(d,cfg,None,ints(0x3098,3,0x30FB,3,0x30FD,1,0x3038));assert s and c and make(d,s,s,c)
print('GL:',fn(gl,'glGetString',S,U)(0x1F02).decode())
create=fn(gl,'glCreateShader',U,U);source=fn(gl,'glShaderSource',None,U,I,C.POINTER(S),C.POINTER(I));compile_=fn(gl,'glCompileShader',None,U);createp=fn(gl,'glCreateProgram',U);attach=fn(gl,'glAttachShader',None,U,U);link=fn(gl,'glLinkProgram',None,U)
def status(obj,program=False):
    kind='Program' if program else 'Shader'; out=I();fn(gl,'glGet'+kind+'iv',None,U,U,C.POINTER(I))(obj,0x8B82 if program else 0x8B81,C.byref(out))
    if not out.value:
        buf=C.create_string_buffer(16384);fn(gl,'glGet'+kind+'InfoLog',None,U,I,C.POINTER(I),P)(obj,len(buf),None,buf);raise RuntimeError(buf.value.decode())
# Evaluate only constant shader expressions, not renderer imports.
module=ast.parse((Path(__file__).resolve().parents[1]/'fsvng/render.py').read_text());shaders={}
for item in module.body:
    if isinstance(item,ast.Assign) and isinstance(item.targets[0],ast.Name) and item.targets[0].id in {'VERT','SHADOW','FRAG','DEPTH_VERT','DEPTH_FRAG','GROUND_VERT','GROUND_FRAG','LINE_VERT','LINE_FRAG'}:
        shaders[item.targets[0].id]=eval(compile(ast.Expression(item.value),'<shader>','eval'),{'__builtins__':{}},shaders)
for v,f in [('VERT','FRAG'),('DEPTH_VERT','DEPTH_FRAG'),('GROUND_VERT','GROUND_FRAG'),('LINE_VERT','LINE_FRAG')]:
    p=createp()
    for name,kind in [(v,0x8B31),(f,0x8B30)]:
        sh=create(kind);src=S(shaders[name].encode());source(sh,1,C.byref(src),None);compile_(sh);status(sh);attach(p,sh)
    link(p);status(p,True);print(v,f,'PASS')
