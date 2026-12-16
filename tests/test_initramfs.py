import gzip
import stat
import sys
import tempfile
import unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/"vm"))
from mkinitramfs import build
class InitramfsTest(unittest.TestCase):
    def test_newc(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp)/"root"; root.mkdir()
            (root/"dev").mkdir()
            (root/"init").write_bytes(b"#!/bin/sh\n")
            (root/"init").chmod(0o755)
            (root/"link").symlink_to("init")
            dest=Path(tmp)/"ram.gz"; build(root,dest)
            b=gzip.decompress(dest.read_bytes())
            p=0; items={}
            while True:
                self.assertEqual(b[p:p+6],b"070701")
                fields=[int(b[p+6+i*8:p+14+i*8],16) for i in range(13)]
                p+=110
                name=b[p:p+fields[11]-1].decode()
                p=(p+fields[11]+3)&~3
                data=b[p:p+fields[6]]
                p=(p+fields[6]+3)&~3
                items[name]=(fields,data)
                if name=="TRAILER!!!": break
            self.assertEqual(p,len(b))
            self.assertEqual(items["init"][1],b"#!/bin/sh\n")
            self.assertTrue(items["init"][0][1]&0o111)
            self.assertTrue(stat.S_ISLNK(items["link"][0][1]))
            self.assertEqual(items["link"][1],b"init")
            self.assertTrue(stat.S_ISCHR(items["dev/console"][0][1]))
            self.assertEqual(items["dev/console"][0][9:11],[5,1])
if __name__=="__main__":
    unittest.main(verbosity=2)
