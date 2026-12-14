import os, stat, subprocess, tempfile, unittest
from pathlib import Path
from types import SimpleNamespace
from fsvng.model import scan
from fsvng.platform_files import is_reparse
from fsvng.preview import load

class PlatformFiles(unittest.TestCase):
    def test_attributes(self):
        self.assertTrue(is_reparse(SimpleNamespace(st_file_attributes=0x400)))
        self.assertFalse(is_reparse(SimpleNamespace(st_file_attributes=0x10)))
        self.assertFalse(is_reparse(SimpleNamespace()))
    def test_unicode_and_spaces(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/'test é space.txt';p.write_text('hello',encoding='utf-8')
            self.assertEqual(load(str(p),p.name),('text','hello',None))
            self.assertEqual(scan(d).root.total,5)
    def test_directory_preview_rejected(self):
        with tempfile.TemporaryDirectory() as d:
            with self.assertRaises((OSError,ValueError)):load(d,'test.txt')
    @unittest.skipUnless(os.name=='nt','NTFS junction test')
    def test_junction_not_followed(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d)/'root';root.mkdir()
            target=Path(d)/'target';target.mkdir();(target/'secret').write_text('hidden')
            junction=root/'junction'
            subprocess.run(['cmd','/c','mklink','/J',str(junction),str(target)],check=True,capture_output=True)
            try:
                result=scan(root)
                self.assertEqual(result.entries,2)
                self.assertEqual(result.root.children[0].kind,'link')
                with self.assertRaises((OSError,ValueError)):load(str(junction),'junction.txt')
            finally:os.rmdir(junction)
