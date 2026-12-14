"""First-person camera and collision math, independent of the Qt event loop."""
import math
import numpy as np

EYE_HEIGHT = .72
RADIUS = .08
STEP_HEIGHT = .55
PITCH_LIMIT = math.radians(85)


def direction(yaw, pitch=0.):
    return np.array([math.sin(yaw)*math.cos(pitch), math.sin(pitch), -math.cos(yaw)*math.cos(pitch)])


def look_angles(vector):
    x,y,z = np.asarray(vector, dtype=float)
    return math.atan2(x,-z), math.atan2(y,math.hypot(x,z))


def perspective(eye,yaw,pitch,aspect,far):
    f=direction(yaw,pitch); r=np.cross(f,[0.,1.,0.]); r/=np.linalg.norm(r); u=np.cross(r,f)
    view=np.eye(4); view[:3,:3]=[r,u,-f]; view[:3,3]=-view[:3,:3]@eye
    near=.015; far=max(100.,float(far)); s=1/math.tan(math.radians(65)/2)
    proj=np.zeros((4,4)); proj[0,0]=s/max(aspect,.01); proj[1,1]=s
    proj[2,2]=(far+near)/(near-far); proj[2,3]=2*far*near/(near-far); proj[3,2]=-1
    return proj@view,r,u


def movement(yaw,pitch,forward,strafe,vertical,fly):
    f=direction(yaw,pitch if fly else 0.); r=np.array([math.cos(yaw),0.,math.sin(yaw)])
    v=f*forward+r*strafe+np.array([0.,vertical if fly else 0.,0.]); n=np.linalg.norm(v)
    return v/max(1.,n)


class Terrain:
    """Walkable tops of rendered cuboids, with short steps and wall sliding.

    This is a navigation approximation, not a rigid-body physics simulation.
    Only visible scene geometry participates; flying intentionally ignores walls.
    """
    def __init__(self, boxes, floor=-.045):
        self.floor=float(floor)
        c=np.asarray([b.center for b in boxes],dtype=float).reshape(-1,3)
        r=np.asarray([b.size for b in boxes],dtype=float).reshape(-1,3)/2
        self.lo=c-r; self.hi=c+r

    def footprint(self,x,z,radius=0.):
        return ((x>=self.lo[:,0]-radius)&(x<=self.hi[:,0]+radius)&
                (z>=self.lo[:,2]-radius)&(z<=self.hi[:,2]+radius))

    def top(self,x,z,ceiling=math.inf):
        mask=self.footprint(x,z)&(self.hi[:,1]<=ceiling+1e-8)
        return max(self.floor,float(np.max(self.hi[mask,1],initial=-np.inf)))

    def blocked(self,x,z,feet):
        mask=self.footprint(x,z,RADIUS)
        return bool(np.any(mask & (self.hi[:,1]>feet+1e-7) & (self.lo[:,1]<feet+EYE_HEIGHT)))

    def spawn(self,x,z):
        # Place the player above any adjacent geometry, including the body radius.
        mask=self.footprint(x,z,RADIUS)
        feet=max(self.floor,float(np.max(self.hi[mask,1],initial=-np.inf)))
        return np.array([x,feet+EYE_HEIGHT,z],dtype=float)

    def walk(self,eye,delta):
        p=np.array(eye,dtype=float); delta=np.asarray(delta,dtype=float).copy(); delta[1]=0.
        # Bounded substeps prevent tunnelling at normal and boosted walk speeds.
        steps=max(1,math.ceil(np.linalg.norm(delta)/(.5*RADIUS)))
        for _ in range(steps):
            for axis in (0,2):
                if abs(delta[axis])<1e-12:continue
                q=p.copy(); q[axis]+=delta[axis]/steps; feet=p[1]-EYE_HEIGHT
                # Reachable support includes radius for approaching a short stair.
                near=self.footprint(q[0],q[2],RADIUS)
                reachable=near & (self.hi[:,1]<=feet+STEP_HEIGHT+1e-8)
                support=max(self.floor,float(np.max(self.hi[reachable,1],initial=-np.inf)))
                if not self.blocked(q[0],q[2],support):
                    q[1]=support+EYE_HEIGHT; p=q
        return p
