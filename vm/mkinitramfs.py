"""Create a gzip-compressed newc archive including /dev/console without root."""
import argparse
import gzip
import os
import stat
from pathlib import Path


def build(root, destination):
    ino=0
    payload=bytearray()

    def align():
        payload.extend(b"\0" * ((-len(payload)) % 4))

    def entry(name, mode, data=b"", rmajor=0, rminor=0):
        nonlocal ino
        ino+=1
        filename=os.fsencode(name)+b"\0"
        vals=(ino,mode,0,0,1,0,len(data),0,0,rmajor,rminor,len(filename),0)
        payload.extend(b"070701"+b"".join(f"{v:08x}".encode() for v in vals))
        payload.extend(filename)
        align()
        payload.extend(data)
        align()

    for p in sorted(root.rglob("*")):
        name=str(p.relative_to(root))
        mode=p.lstat().st_mode
        if stat.S_ISLNK(mode):
            data=os.fsencode(os.readlink(p))
        elif stat.S_ISREG(mode):
            data=p.read_bytes()
        elif stat.S_ISDIR(mode):
            data=b""
        else:
            raise ValueError(f"unexpected file type: {p}")
        entry(name,mode,data)
    entry("dev/console",stat.S_IFCHR | 0o600,rmajor=5,rminor=1)
    entry("dev/null",stat.S_IFCHR | 0o666,rmajor=1,rminor=3)
    entry("TRAILER!!!",0)
    destination.write_bytes(gzip.compress(payload,mtime=0))


if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("root",type=Path)
    parser.add_argument("archive",type=Path)
    args=parser.parse_args()
    build(args.root,args.archive)
