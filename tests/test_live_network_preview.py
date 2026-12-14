import errno, os, stat, tempfile, unittest
from pathlib import Path
from types import SimpleNamespace
from fsvng.network import parse, parent, name, scan_sftp, normalize
from fsvng.model import Node, scan, layout, Cancelled, Box
from fsvng.live import changes, transition_boxes, signature
from fsvng.preview import load, category, TEXT_LIMIT, IMAGE_LIMIT, open_regular

def attr(name,kind,size=0,mtime=1):
    return SimpleNamespace(filename=name,st_mode=kind|0o755,st_size=size,st_mtime=mtime)
class FakeSFTP:
    def normalize(self,p):return p
    def stat(self,p):return attr(p,stat.S_IFDIR)
    def listdir_iter(self,p,read_aheads=8):
        if p=='/data':yield from [attr('a b#%.txt',stat.S_IFREG,15),attr('dir',stat.S_IFDIR),attr('link',stat.S_IFLNK,5)]
        elif p=='/data/dir':yield attr('nested',stat.S_IFREG,100)
        else:raise AssertionError(p)
class Network(unittest.TestCase):
    def test_uri(self):
        r=parse('ssh://joe@[2001:db8::1]:2222/data/a%20b%23%25.txt');self.assertEqual(r.path,'/data/a b#%.txt');self.assertEqual(r.port,2222);self.assertEqual(name(r.uri()),'a b#%.txt');self.assertEqual(parent(r.uri()),'sftp://joe@[2001:db8::1]:2222/data');self.assertEqual(parent('sftp://joe@host/'),'sftp://joe@host/')
    def test_invalid(self):
        for p in ['sftp://host/path','sftp://u:p@host/','sftp://u@host:0/','sftp://u@host/a#b','sftp://u@host/%00']:
            with self.subTest(p=p),self.assertRaises(ValueError):parse(p)
    def test_remote_scan(self):
        r=scan_sftp(FakeSFTP(),parse('sftp://u@host/data'));self.assertEqual(r.entries,5);self.assertEqual(r.root.total,120);self.assertEqual(len(layout(r.root).boxes),5);self.assertFalse(r.root.partial)
    def test_limits(self):
        r=scan_sftp(FakeSFTP(),parse('sftp://u@host/data'),limit=2);self.assertTrue(r.limited);self.assertTrue(r.root.partial);self.assertEqual(r.entries,2)
        with self.assertRaises(Cancelled):scan_sftp(FakeSFTP(),parse('sftp://u@host/data'),cancelled=lambda:True)
    def test_permission(self):
        class Denied(FakeSFTP):
            def listdir_iter(self,p,read_aheads=8):
                if p.endswith('/dir'):raise PermissionError(errno.EACCES,'denied')
                yield from super().listdir_iter(p,read_aheads)
        r=scan_sftp(Denied(),parse('sftp://u@host/data'));self.assertEqual(r.errors,1);self.assertTrue(r.root.partial)
    def test_transport_error(self):
        class Disconnected(FakeSFTP):
            def listdir_iter(self,p,read_aheads=8):raise OSError('connection lost')
        with self.assertRaises(OSError):scan_sftp(Disconnected(),parse('sftp://u@host/data'))
class Live(unittest.TestCase):
    def test_changes(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d);(p/'a').write_text('a');(p/'b').write_text('b');old=scan(d).root
            (p/'a').write_text('larger');(p/'b').unlink();(p/'c').touch();new=scan(d).root
            found={(c.kind,Path(c.path).name) for c in changes(old,new)}
            self.assertTrue({('Modified','a'),('Deleted','b'),('Created','c')}<=found);self.assertNotEqual(signature(old),signature(new));self.assertFalse(changes(new,new))
    def test_partial(self):
        old=Node('/r','dir',children=[Node('/r/a','dir',children=[Node('/r/a/f','file')]),Node('/r/b','file')]);new=Node('/r','dir',partial=True,children=[Node('/r/a','dir',issue='denied',partial=True)])
        self.assertEqual([(c.kind,c.path) for c in changes(old,new)],[('Deleted','/r/b')])
    def test_transition(self):
        a=Node('/a','file');b=Node('/b','file');c=Node('/c','file');box=lambda n,x:Box(n,(x,0,0),(2,2,2),(1,1,1));old=[box(a,0),box(b,0)];new=[box(a,10),box(c,2)]
        mid={b.node.path:b for b in transition_boxes(old,new,.5)};self.assertEqual(mid['/a'].center,(5,0,0));self.assertEqual(mid['/c'].size,(1,1,1));self.assertEqual(mid['/b'].size,(1,1,1));self.assertEqual(len(transition_boxes(old,new,1)),2)
class Preview(unittest.TestCase):
    def test_text_and_binary(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/'data.txt';p.write_text('x'*(TEXT_LIMIT+1));kind,value,_=load(str(p),p.name);self.assertEqual(kind,'text');self.assertIn('truncated',value)
            p.write_bytes(b'\0x');self.assertEqual(load(str(p),p.name)[0],'info')
    def test_image_limit(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/'image.png';p.write_bytes(b'abc');self.assertEqual(load(str(p),p.name),('image',b'abc',None));p.touch();os.truncate(p,IMAGE_LIMIT+1)
            with self.assertRaises(ValueError):load(str(p),p.name)
    def test_symlink(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d);(p/'a').write_text('secret')
            try:(p/'link').symlink_to(p/'a')
            except OSError:self.skipTest('Symlink creation not permitted')
            with self.assertRaises(OSError):load(str(p/'link'),'link.txt')
    @unittest.skipUnless(hasattr(os,'mkfifo'),'POSIX FIFO test')
    def test_fifo(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d);os.mkfifo(p/'pipe')
            with self.assertRaises(ValueError):load(str(p/'pipe'),'pipe.txt')
    def test_media_category(self):
        self.assertEqual(category('x.mp4'),'media');self.assertEqual(category('x.py'),'text');self.assertEqual(category('x.webp'),'image')
if __name__=='__main__':unittest.main()
