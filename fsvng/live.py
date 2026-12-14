"""Snapshot comparison: suppress false additions/deletions in incomplete branches."""
from dataclasses import dataclass
from .network import parent

def index(root):
    out={}; stack=[root]
    while stack:
        n=stack.pop();out[n.path]=n;stack.extend(n.children)
    return out

@dataclass(frozen=True)
class Change:
    kind:str
    path:str
    size:int=0

def absent(path, nodes):
    # A missing descendant is confirmed only if its nearest existing ancestor
    # was successfully enumerated. Partial totals may originate elsewhere.
    p=parent(path)
    while p not in nodes:
        q=parent(p)
        if p==q:return False
        p=q
    n=nodes[p]
    return not n.issue and n.kind!='unknown'

def changes(old,new):
    a,b=index(old),index(new);out=[]
    for p in sorted(b.keys()-a.keys()):
        if absent(p,a):out.append(Change('Created',p,b[p].total))
    for p in sorted(a.keys()-b.keys()):
        if absent(p,b):out.append(Change('Deleted',p,a[p].total))
    for p in sorted(a.keys()&b.keys()):
        x,y=a[p],b[p]
        if (x.kind,x.size,x.mtime)!=(y.kind,y.size,y.mtime) and x.kind!='unknown' and y.kind!='unknown':
            out.append(Change('Modified',p,y.total))
    return out

def signature(root):
    return {p:(n.kind,n.size,n.mtime,n.total,n.partial,n.issue,n.count) for p,n in index(root).items()}

def transition_boxes(old,new,t):
    """Interpolate matching cuboids; grow new ones and shrink removed ones."""
    from .model import Box
    t=max(0.,min(1.,t));t=t*t*(3-2*t)
    a={b.node.path:b for b in old};b={b.node.path:b for b in new};out=[]
    def lerp(x,y):return tuple(i+(j-i)*t for i,j in zip(x,y))
    for path,end in b.items():
        start=a.get(path)
        if start:out.append(Box(end.node,lerp(start.center,end.center),lerp(start.size,end.size),end.color))
        else:out.append(Box(end.node,end.center,tuple(max(.001,s*t) for s in end.size),end.color))
    if t<1:
        for path,start in a.items():
            if path not in b:out.append(Box(start.node,start.center,tuple(max(.001,s*(1-t)) for s in start.size),start.color))
    return out
