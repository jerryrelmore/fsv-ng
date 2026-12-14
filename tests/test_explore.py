import unittest, math
import numpy as np
from fsvng.explore import Terrain, EYE_HEIGHT, direction, look_angles, perspective, movement, PITCH_LIMIT
from fsvng.model import Box, Node, pick


def box(center,size):return Box(Node('/x','file'),center,size,(1,1,1))


class Explore(unittest.TestCase):
    def test_heading_and_pitch(self):
        for yaw in [-2.,0.,math.pi/2,2.]:
            for pitch in [-.8,0.,.8]:
                d=direction(yaw,pitch); a,b=look_angles(d)
                np.testing.assert_allclose(direction(a,b),d,atol=1e-12)
    def test_matrix_and_crosshair(self):
        for yaw,pitch in [(0,0),(1,.6),(-2,-PITCH_LIMIT)]:
            eye=np.array([5.,3.,8.]); d=direction(yaw,pitch); b=box(tuple(eye+d*4),(1,1,1))
            m,r,u=perspective(eye,yaw,pitch,1.5,1000)
            self.assertTrue(np.isfinite(m).all());self.assertAlmostEqual(np.dot(d,r),0.);self.assertAlmostEqual(np.dot(d,u),0.)
            self.assertIs(pick([b],m,450,300,900,600),b.node)
    def test_walk_flat_and_diagonal(self):
        t=Terrain([]);eye=t.spawn(0,0);d=movement(0,.8,1,1,1,False)
        self.assertAlmostEqual(np.linalg.norm(d),1.);self.assertEqual(d[1],0)
        q=t.walk(eye,d*3);np.testing.assert_allclose(q,eye+d*3)
    def test_fly_direction(self):
        d=movement(math.pi/2,.5,1,0,0,True);np.testing.assert_allclose(d,direction(math.pi/2,.5))
        self.assertGreater(d[1],0.);self.assertAlmostEqual(np.linalg.norm(movement(0,.5,1,1,1,True)),1.)
    def test_step_up_and_down(self):
        t=Terrain([box((0,.21,0),(2,.42,2))]); eye=t.spawn(0,2)
        q=t.walk(eye,[0,0,-2]);self.assertAlmostEqual(q[1],.42+EYE_HEIGHT)
        q=t.walk(q,[0,0,-2]);self.assertAlmostEqual(q[1],t.floor+EYE_HEIGHT)
    def test_wall_no_tunnelling(self):
        t=Terrain([box((0,1,0),(2,2,.1))]);eye=t.spawn(0,2)
        q=t.walk(eye,[0,0,-4]);self.assertGreaterEqual(q[2],.13-1e-8);self.assertFalse(t.blocked(q[0],q[2],q[1]-EYE_HEIGHT))
    def test_slide_along_wall(self):
        t=Terrain([box((0,1,0),(.2,2,10))]);eye=t.spawn(1,0)
        q=t.walk(eye,[-2,0,2]);self.assertGreater(q[0],.17);self.assertAlmostEqual(q[2],2.)
    def test_stacked_platforms(self):
        t=Terrain([box((0,.21,0),(4,.42,4)),box((0,.665,0),(1,.42,1))]); eye=t.spawn(0,3)
        q=t.walk(eye,[0,0,-3]);self.assertAlmostEqual(q[1],.875+EYE_HEIGHT)
        self.assertFalse(t.blocked(q[0],q[2],q[1]-EYE_HEIGHT))
    def test_safe_spawn(self):
        t=Terrain([box((0,1,0),(2,2,2))]);q=t.spawn(1.04,0)
        self.assertAlmostEqual(q[1],2+EYE_HEIGHT);self.assertFalse(t.blocked(q[0],q[2],q[1]-EYE_HEIGHT))
