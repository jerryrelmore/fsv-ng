import unittest, math
import numpy as np
from fsvng.visual import bounds, ground_bounds, light_matrix, LIGHT, overview_frame, overview_point, overview_world, interpolate
from fsvng.model import Node, Box

class Visual(unittest.TestCase):
    def test_bounds(self):
        a,b=bounds([Box(Node('/x','file'),(1,2,3),(2,4,6),(1,1,1))])
        np.testing.assert_allclose(a,[0,0,0]);np.testing.assert_allclose(b,[2,4,6])
        a,b=bounds([]);self.assertTrue(np.all(b>a))
    def test_light_clip(self):
        for lo,hi in [(np.array([-20.,0.,-20.]),np.array([20.,3.,20.])),(np.array([-900.,0.,-2.]),np.array([900.,5.,42.]))]:
            a,b=ground_bounds(lo,hi);m=light_matrix(a,b)
            corners=np.array([[x,y,z,1.] for x in (a[0],b[0]) for y in (a[1],b[1]) for z in (a[2],b[2])]);q=(m@corners.T).T
            self.assertTrue(np.all(np.abs(q[:,:3])<1))
            # Direction toward light must map to smaller depth.
            c=(a+b)/2;self.assertLess((m@np.r_[c+LIGHT,1])[2],(m@np.r_[c,1])[2])
    def test_overview_roundtrip(self):
        lo,hi=np.array([-40.,0.,-10.]),np.array([100.,3.,30.]);f=overview_frame(lo,hi,204,146)
        for x in (-40,0,100):
            for z in (-10,0,30):
                p=overview_point([x,z],f);self.assertTrue(np.all(p>0));self.assertTrue(np.all(p<[204,146]));np.testing.assert_allclose(overview_world(p,f),[x,z],atol=1e-10)
        np.testing.assert_allclose(overview_point([30,10],f),[102,73])
    def test_transition(self):
        a=(np.array([0.,0.,0.]),100.,math.radians(350),.5);b=(np.array([8.,2.,4.]),1.,math.radians(10),1.)
        c=interpolate(a,b,.5);np.testing.assert_allclose(c[0],[4,1,2]);self.assertAlmostEqual(c[1],10);self.assertAlmostEqual(c[2],2*math.pi);self.assertAlmostEqual(c[3],.75)
        for t,end in [(-1,a),(2,b)]:
            c=interpolate(a,b,t);np.testing.assert_allclose(c[0],end[0]);self.assertAlmostEqual(c[1],end[1]);self.assertAlmostEqual(math.sin(c[2]),math.sin(end[2]))
    def test_extreme_scale(self):
        a,b=ground_bounds(np.zeros(3),np.array([1e6,5,40]));m=light_matrix(a,b);self.assertTrue(np.isfinite(m).all());self.assertGreater(abs(np.linalg.det(m)),0)
