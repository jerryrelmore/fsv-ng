"""Read-only scanner and deterministic 3D layouts, independent of the GUI."""
from dataclasses import dataclass, field
from collections import deque
from functools import lru_cache
import os, stat, math, time, colorsys
from pathlib import Path
import numpy as np
from .platform_files import is_reparse

@dataclass(eq=False, slots=True)
class Node:
    path: str
    kind: str
    size: int = 0
    mtime: float = 0
    children: list = field(default_factory=list)
    issue: str = ''
    total: int = 0
    count: int = 1
    partial: bool = False
    @property
    def name(self):
        from .network import name
        return name(self.path)

@dataclass
class Scan:
    root: Node
    entries: int
    errors: int
    skipped: int
    limited: bool

class Cancelled(Exception): pass

def scan(path, *, limit=100_000, cross_mounts=False, cancelled=lambda:False, progress=lambda n:None):
    path=os.path.abspath(os.path.expanduser(path))
    # An explicitly chosen directory symlink may be resolved, but never follow links in the scan.
    path=os.path.realpath(path)
    st=os.stat(path)
    if not stat.S_ISDIR(st.st_mode): raise NotADirectoryError(path)
    root=Node(path,'dir',mtime=st.st_mtime)
    queue=deque([(root,0)]); nodes=[root]; errors=skipped=0; limited=False
    while queue:
        if cancelled(): raise Cancelled()
        parent,depth=queue.popleft()
        if len(nodes)>=limit or depth>=64:
            parent.partial=True; parent.issue='Scan entry/depth limit'; limited=True; continue
        try:
            with os.scandir(parent.path) as entries:
                for ent in entries:
                    if cancelled(): raise Cancelled()
                    if len(nodes)>=limit:
                        parent.partial=True; parent.issue='Scan entry limit'; limited=True; break
                    try:
                        s=ent.stat(follow_symlinks=False); mode=s.st_mode
                        kind='link' if stat.S_ISLNK(mode) or is_reparse(s) else 'dir' if stat.S_ISDIR(mode) else 'file' if stat.S_ISREG(mode) else 'special'
                        n=Node(ent.path,kind,s.st_size if kind!='dir' else 0,s.st_mtime)
                        if kind=='dir':
                            if not cross_mounts and s.st_dev!=st.st_dev:
                                n.issue='Other filesystem (not scanned)'; n.partial=True; skipped+=1
                            else: queue.append((n,depth+1))
                    except OSError as e:
                        n=Node(ent.path,'unknown',issue=str(e),partial=True); errors+=1
                    parent.children.append(n); nodes.append(n)
                    if len(nodes)%512==0: progress(len(nodes))
        except OSError as e:
            parent.issue=str(e); parent.partial=True; errors+=1
    for n in reversed(nodes):
        n.total=n.size+sum(c.total for c in n.children)
        n.count=1+sum(c.count for c in n.children)
        n.partial=n.partial or any(c.partial for c in n.children)
        n.children.sort(key=lambda c:(c.kind!='dir',-c.total,c.name.casefold()))
    progress(len(nodes)); return Scan(root,len(nodes),errors,skipped,limited)

def human(n):
    v=float(n)
    for unit in ('B','KiB','MiB','GiB','TiB','PiB'):
        if v<1024 or unit=='PiB': return f'{int(v)} B' if unit=='B' else f'{v:,.1f} {unit}'
        v/=1024

PALETTE={'dir':(.18,.48,.64),'link':(.77,.43,.94),'special':(.52,.57,.65),'unknown':(.65,.28,.30)}
GROUPS=[({'png','jpg','jpeg','gif','webp','svg','bmp','tiff','heic'},(.32,.78,.66)),({'mp4','mkv','mov','avi','webm','mp3','wav','flac','ogg'},(.78,.42,.68)),({'zip','gz','xz','7z','tar','deb','iso','rar','bz2'},(.95,.63,.26)),({'py','js','ts','c','cpp','h','rs','go','java','sh','html','css','json','yaml','yml','toml'},(.35,.70,.96)),({'pdf','txt','md','doc','docx','odt','xls','xlsx','csv','pptx'},(.83,.82,.39))]

def color(n,mode='type'):
    if n.kind!='file': return PALETTE.get(n.kind,(.5,.5,.5))
    if mode=='age':
        age=max(0,time.time()-n.mtime)/86400; t=min(1,math.log1p(age)/math.log1p(3650))
        return colorsys.hsv_to_rgb(.34+.28*t,.67,.92)
    if mode=='size':
        t=min(1,math.log1p(n.size)/math.log1p(10*1024**3)); return colorsys.hsv_to_rgb(.63*(1-t),.75,.92)
    ext=n.name.rsplit('.',1)[-1].lower() if '.' in n.name else ''
    for group,c in GROUPS:
        if ext in group:return c
    return (.56,.64,.76)

@dataclass(slots=True)
class Box:
    node: Node
    center: tuple
    size: tuple
    color: tuple

@dataclass
class Scene:
    boxes: list = field(default_factory=list)
    lines: list = field(default_factory=list)
    omitted: bool = False

# Squarified treemap, sizes are exact relative to provided weights.
def treemap(items, rect):
    x,z,w,h=rect
    if not items or w<=0 or h<=0:return []
    total=sum(v for _,v in items)
    pending=deque((n,v*w*h/total) for n,v in sorted(items,key=lambda p:p[1],reverse=True)); out=[]
    def worst(row,side):
        vals=[a for _,a in row]; s=sum(vals)
        return max(side*side*max(vals)/(s*s),s*s/(side*side*min(vals)))
    while pending and w>1e-12 and h>1e-12:
        side=min(w,h); row=[pending.popleft()]
        while pending and worst(row+[pending[0]],side)<=worst(row,side): row.append(pending.popleft())
        area=sum(v for _,v in row)
        if w>=h:
            strip=area/h; pos=z
            for n,a in row:
                length=a/strip; out.append((n,(x,pos,strip,length))); pos+=length
            x+=strip; w-=strip
        else:
            strip=area/w; pos=x
            for n,a in row:
                length=a/strip; out.append((n,(pos,z,length,strip))); pos+=length
            z+=strip; h-=strip
    return out

def block_height(n, scaling='size'):
    """Size-dependent world height, independent of zoom, depth and layout mode.

    Files use logical bytes; directories use the scanned descendant total. A
    logarithm keeps empty and tiny files visible alongside multi-GiB files.
    Directory platforms use a bounded, gentler curve so they remain walkable.
    """
    if scaling == 'uniform':
        return .42
    if scaling != 'size':
        raise ValueError(f'Unknown height scaling: {scaling}')
    value = max(0, n.total if n.kind == 'dir' else n.size)
    magnitude = math.log10(1 + value)
    if n.kind == 'dir':
        return .22 + .28 * (-math.expm1(-magnitude / 5.))
    return .18 + .62 * magnitude


def layout(root,mode='map',depth=2,scheme='type',budget=5000,height_scaling='size'):
    scene=Scene()
    def add(n,c,s):
        if len(scene.boxes)>=budget:scene.omitted=True; return False
        scene.boxes.append(Box(n,tuple(c),tuple(s),color(n,scheme))); return True
    @lru_cache(maxsize=None)
    def children(n):
        # Limit high-fanout directories without hiding that the view is incomplete.
        if len(n.children)>600:scene.omitted=True
        return sorted(n.children,key=lambda c:(-c.total,c.name.casefold()))[:600]
    if mode=='map':
        def walk(n,rect,y,d):
            x,z,w,h=rect; pad=min(w,h)*.045; x+=pad;z+=pad;w-=2*pad;h-=2*pad
            height=block_height(n,height_scaling)
            if not add(n,(x+w/2,y+height/2,z+h/2),(w,height,h)):return
            if n.kind=='dir' and d>0 and n.children:
                kids=children(n); weight_floor=max(1,sum(c.total for c in kids)*.00015)
                for child,r in treemap([(c,max(weight_floor,c.total)) for c in kids],(x,z,w,h)):
                    if len(scene.boxes)>=budget:scene.omitted=True;break
                    walk(child,r,y+height+.035,d-1)
        walk(root,(-20,-20,40,40),0,depth)
    else:
        # Allocate disjoint horizontal bands to child directory subtrees; files sit atop platforms.
        @lru_cache(maxsize=None)
        def width(n,d):
            if d<=0:return 5.0
            dirs=[c for c in children(n) if c.kind=='dir'][:100]
            return max(5.,sum(width(c,d-1)+1.5 for c in dirs))
        def walk(n,x,z,d):
            platform=block_height(n,height_scaling)
            if not add(n,(x,platform/2,z),(4.6,platform,4.6)):return
            kids=children(n) if d>0 else []
            files=[c for c in kids if c.kind!='dir']; dirs=[c for c in kids if c.kind=='dir']
            if len(dirs)>100:scene.omitted=True;dirs=dirs[:100]
            # Fit columns on each platform, using the same size scaling as MapV.
            cols=max(1,math.ceil(math.sqrt(len(files)))); step=4.15/cols
            for i,c in enumerate(files):
                h=block_height(c,height_scaling)
                if not add(c,(x-2.075+(i%cols+.5)*step,platform+h/2,z-2.075+(i//cols+.5)*step),(step*.78,h,step*.78)):break
            spans=[width(c,d-1) for c in dirs]; cursor=x-sum(s+1.5 for s in spans)/2
            for c,s in zip(dirs,spans):
                if len(scene.boxes)>=budget:scene.omitted=True;break
                cx=cursor+s/2+.75; cursor+=s+1.5
                scene.lines.append(((x,.12,z+2.3),(cx,.12,z+7.7)))
                walk(c,cx,z+10,d-1)
        walk(root,0,0,depth)
    return scene

# Camera and CPU ray/box picking; identical projection used by GL.
def camera(target,distance,yaw,pitch,aspect):
    target=np.asarray(target,dtype=float)
    eye=target+distance*np.array([math.sin(yaw)*math.cos(pitch),math.sin(pitch),math.cos(yaw)*math.cos(pitch)])
    f=(target-eye);f/=np.linalg.norm(f); right=np.cross(f,[0,1,0]);right/=np.linalg.norm(right); up=np.cross(right,f)
    view=np.eye(4);view[:3,:3]=[right,up,-f];view[:3,3]=-view[:3,:3]@eye
    near=max(.01,distance/10000);far=max(1000,distance*30); s=1/math.tan(math.radians(45)/2)
    proj=np.zeros((4,4));proj[0,0]=s/max(aspect,.01);proj[1,1]=s;proj[2,2]=(far+near)/(near-far);proj[2,3]=2*far*near/(near-far);proj[3,2]=-1
    return proj@view,right,up

def pick(boxes,mvp,x,y,w,h):
    if not boxes:return None
    inv=np.linalg.inv(mvp); points=[]
    for z in (-1,1):
        v=inv@np.array([2*x/w-1,1-2*y/h,z,1]);points.append(v[:3]/v[3])
    origin=points[0]; direction=points[1]-origin;direction/=np.linalg.norm(direction)
    c=np.asarray([b.center for b in boxes]);s=np.asarray([b.size for b in boxes])/2
    # Handle exactly parallel rays without divide-by-zero or NaNs.
    tmin=np.full(len(boxes),-np.inf);tmax=np.full(len(boxes),np.inf)
    for i in range(3):
        lo=c[:,i]-s[:,i];hi=c[:,i]+s[:,i]
        if abs(direction[i])<1e-12:
            tmax[(origin[i]<lo)|(origin[i]>hi)]=-np.inf;continue
        a=(lo-origin[i])/direction[i];b=(hi-origin[i])/direction[i]
        tmin=np.maximum(tmin,np.minimum(a,b));tmax=np.minimum(tmax,np.maximum(a,b))
    valid=tmax>=np.maximum(tmin,0); dist=np.where(valid,np.maximum(tmin,0),np.inf);i=int(np.argmin(dist))
    return boxes[i].node if np.isfinite(dist[i]) else None
