import os, tempfile, unittest, math
from pathlib import Path
import numpy as np
from fsvng.model import scan, layout, treemap, Node, Box, pick, camera, Cancelled, human

class Core(unittest.TestCase):
    def setUp(self):
        self.t=tempfile.TemporaryDirectory();self.p=Path(self.t.name)
        (self.p/'a').mkdir();(self.p/'a'/'nested').mkdir();(self.p/'a'/'file.bin').write_bytes(b'a'*2000);(self.p/'a'/'nested'/'test.txt').write_bytes(b'b'*31);(self.p/'empty').mkdir();(self.p/'zero').touch();(self.p/'image.png').write_bytes(b'x'*42)
        try:(self.p/'loop').symlink_to(self.p,target_is_directory=True);self.has_link=True
        except OSError:(self.p/'loop').touch();self.has_link=False
    def tearDown(self):self.t.cleanup()
    def test_scan(self):
        r=scan(self.p);self.assertEqual(r.entries,9);self.assertEqual(r.root.total,2073+os.lstat(self.p/'loop').st_size);self.assertFalse(r.root.partial)
        a=next(n for n in r.root.children if n.name=='a');self.assertEqual(a.total,2031);self.assertEqual(a.count,4)
        link=next(n for n in r.root.children if n.name=='loop');self.assertEqual(link.kind,'link' if self.has_link else 'file');self.assertFalse(link.children)
    def test_limit(self):
        r=scan(self.p,limit=3);self.assertEqual(r.entries,3);self.assertTrue(r.limited);self.assertTrue(r.root.partial)
    def test_cancel(self):
        with self.assertRaises(Cancelled):scan(self.p,cancelled=lambda:True)
    def test_missing(self):
        with self.assertRaises(FileNotFoundError):scan(self.p/'does-not-exist')
    def test_file_root(self):
        with self.assertRaises(NotADirectoryError):scan(self.p/'zero')
    def test_layouts(self):
        r=scan(self.p)
        for mode in ('map','tree'):
            s=layout(r.root,mode,4);self.assertEqual(len(s.boxes),9);self.assertEqual(len({b.node.path for b in s.boxes}),9)
            self.assertTrue(all(v>0 and math.isfinite(v) for b in s.boxes for v in b.size));self.assertTrue(all(math.isfinite(v) for b in s.boxes for v in b.center))
            self.assertEqual(len(s.lines),3 if mode=='tree' else 0)
            c=layout(r.root,mode,4,budget=3);self.assertEqual(len(c.boxes),3);self.assertTrue(c.omitted)
    def test_treemap(self):
        weights=[('a',10),('b',5),('c',1),('d',1),('e',.001)];rects=treemap(weights,(0,0,20,10));self.assertEqual(len(rects),len(weights))
        for name,(x,z,w,h) in rects:
            self.assertAlmostEqual(w*h,dict(weights)[name]*200/sum(dict(weights).values()));self.assertGreaterEqual(x,-1e-8);self.assertGreaterEqual(z,-1e-8);self.assertLessEqual(x+w,20+1e-8);self.assertLessEqual(z+h,10+1e-8)
        for i,(_, (x,z,w,h)) in enumerate(rects):
            for _,(a,b,c,d) in rects[i+1:]:self.assertLessEqual(max(0,min(x+w,a+c)-max(x,a))*max(0,min(z+h,b+d)-max(z,b)),1e-8)
    def test_pick(self):
        n=Node('/near','file');far=Node('/far','file');boxes=[Box(far,(0,0,-2),(1,1,1),(1,1,1)),Box(n,(0,0,0),(1,1,1),(1,1,1))];m,_,_=camera([0,0,0],10,0,0,1)
        self.assertIs(pick(boxes,m,400,400,800,800),n);self.assertIsNone(pick(boxes,m,0,0,800,800));self.assertIsNone(pick([],m,400,400,800,800))
    def test_human(self):self.assertEqual(human(1024),'1.0 KiB')
    def test_large_layout(self):
        root=Node('/root','dir');root.children=[Node(f'/root/{i}','file',size=i,total=i) for i in range(10000)]
        for mode in ('map','tree'):
            s=layout(root,mode,2);self.assertTrue(s.omitted);self.assertLessEqual(len(s.boxes),601)

if __name__=='__main__':unittest.main()
