"""Pure geometry for lighting, overview navigation and camera transitions."""
import math
import numpy as np

LIGHT = np.array([-.55, .88, .48], dtype=float)
LIGHT /= np.linalg.norm(LIGHT)


def bounds(boxes):
    if not boxes:
        return np.array([-1., 0., -1.]), np.array([1., 1., 1.])
    c = np.array([b.center for b in boxes]); r = np.array([b.size for b in boxes])/2
    return (c-r).min(axis=0), (c+r).max(axis=0)


def light_matrix(lo, hi):
    """World -> orthographic light clip coordinates, including receiver floor."""
    lo, hi = np.asarray(lo), np.asarray(hi)
    center = (lo+hi)/2
    right = np.cross([0.,1.,0.], LIGHT); right /= np.linalg.norm(right)
    up = np.cross(LIGHT, right)
    view = np.eye(4); view[:3,:3] = [right,up,LIGHT]; view[:3,3] = -view[:3,:3] @ center
    corners = np.array([[x,y,z,1.] for x in (lo[0],hi[0]) for y in (lo[1],hi[1]) for z in (lo[2],hi[2])])
    coords = (view @ corners.T).T[:,:3]
    a,b = coords.min(axis=0), coords.max(axis=0)
    pad = max(.2, np.linalg.norm(hi-lo)*.025); a-=pad; b+=pad
    span = np.maximum(b-a, .001)
    proj = np.eye(4); proj[0,0],proj[1,1],proj[2,2] = 2/span[0],2/span[1],-2/span[2]
    proj[:3,3] = -proj.diagonal()[:3]*(a+b)/2
    return proj @ view


def ground_bounds(lo, hi):
    span = max(hi[0]-lo[0],hi[2]-lo[2],1.)
    margin = max(2.,span*.12)
    a = np.array([lo[0]-margin,lo[1]-.045,lo[2]-margin])
    b = np.array([hi[0]+margin,hi[1],hi[2]+margin])
    return a,b


def overview_frame(lo,hi,width,height,pad=7.):
    """Aspect-preserving world XZ to top-down screen mapping."""
    span = np.maximum(np.asarray(hi)[[0,2]]-np.asarray(lo)[[0,2]], .01)
    scale = min(max(1.,width-2*pad)/span[0],max(1.,height-2*pad)/span[1])
    origin = np.array([width,height])/2 - (np.asarray(lo)[[0,2]]+np.asarray(hi)[[0,2]])/2*scale
    return origin,scale


def overview_point(xz, frame):
    origin,scale = frame
    return np.asarray(xz)*scale+origin


def overview_world(point,frame):
    origin,scale = frame
    return (np.asarray(point)-origin)/scale


def interpolate(start,end,t):
    """Smoothstep in position/angles, geometric interpolation in zoom distance."""
    t = max(0.,min(1.,t)); t=t*t*(3.-2.*t)
    a,ad,ay,ap=start; b,bd,by,bp=end
    dy = (by-ay+math.pi)%(2*math.pi)-math.pi
    return (np.asarray(a)*(1-t)+np.asarray(b)*t,
            math.exp(math.log(ad)*(1-t)+math.log(bd)*t), ay+dy*t, ap*(1-t)+bp*t)
