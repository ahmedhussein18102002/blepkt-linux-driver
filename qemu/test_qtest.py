"""MMIO smoke test of the patched QEMU with virtual time; no guest kernel."""
import argparse
import subprocess
from pathlib import Path
BASE=0x0b000000
class QTest:
    def __init__(self, exe):
        self.p=subprocess.Popen([exe,"-machine","virt,gic-version=2","-cpu","cortex-a57",
                                 "-accel","qtest","-display","none","-serial","none",
                                 "-monitor","none","-qtest","stdio"],stdin=subprocess.PIPE,
                                stdout=subprocess.PIPE,text=True,bufsize=1)
    def cmd(self, command):
        self.p.stdin.write(command+"\n"); self.p.stdin.flush()
        for line in self.p.stdout:
            if line.startswith("OK"):
                return line.split()[1:]
            if line.startswith("FAIL"):
                raise RuntimeError(line)
        raise RuntimeError("QEMU exited")
    def write(self,off,val):
        self.cmd(f"writel {BASE+off:#x} {val:#x}")
    def read(self,off):
        return int(self.cmd(f"readl {BASE+off:#x}")[0],0)
    def check(self,off,val):
        got=self.read(off)
        assert got==val,(hex(off),hex(got),hex(val))
    def close(self):
        self.p.terminate()
        self.p.wait(timeout=5)
def main():
    parser=argparse.ArgumentParser()
    parser.add_argument("qemu",type=Path)
    args=parser.parse_args()
    q=QTest(str(args.qemu.resolve()))
    try:
        q.check(0,0x42500101)
        q.write(0x10,37); q.write(0x18,5)
        q.write(0x100,0x4c420300); q.write(0x104,0x45)
        q.write(0x1c,1); q.write(4,1); q.check(8,1)
        q.cmd("clock_step 1000000")
        q.check(8,2); q.check(0x20,1); q.check(0x28,0x945073)
        q.check(0x300,0xed15d18d); q.check(0x304,0x7e6c8e78)
        q.write(0x20,1); q.check(0x20,0); q.check(8,2)
        q.write(4,1); q.write(4,2)
        q.cmd("clock_step 1000000")
        q.check(8,0); q.check(0x20,0)
        print("PASS: QEMU MMIO, timer completion, W1C and reset")
    finally:
        q.close()
if __name__=="__main__":
    main()
