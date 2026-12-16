"""Generate and run RTL scoreboard against independent Python reference."""
import argparse
import random
import subprocess
import sys
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "model"))
from ble_model import process

PREFIX = """`timescale 1ns/1ps
module tb;
reg clk=0, rst_n=0, wr_en=0;
reg [11:0] wr_addr=0, rd_addr=0;
reg [31:0] wr_data=0;
wire [31:0] rd_data;
wire irq;
integer t;
always #5 clk=~clk;
blepkt_core dut(.*);
task wr(input [11:0] addr,input [31:0] value);
begin @(negedge clk); wr_addr=addr; wr_data=value; wr_en=1;
@(negedge clk); wr_en=0; end
endtask
task ck(input [11:0] addr,input [31:0] expected);
begin rd_addr=addr; #1;
if(rd_data !== expected) $fatal(1,"addr %h expected %h got %h t=%0t",addr,expected,rd_data,$time);
end endtask
task finish_job;
begin t=0; rd_addr=12'h008; #1;
while(rd_data[0] && t<300) begin @(negedge clk); #1; t=t+1; end
if(t==300) $fatal(1,"timeout");
end endtask
initial begin
repeat(2) @(negedge clk); rst_n=1;
ck(12'h000,32'h42500101);
ck(12'h014,32'h555555);
// Abort an active long operation, including any pending event.
wr(12'h018,257); wr(12'h01c,1); wr(12'h004,1);
ck(12'h008,1); wr(12'h004,2); repeat(300) @(negedge clk);
ck(12'h008,0); ck(12'h020,0); if(irq) $fatal(1,"late IRQ");
"""
def wr(addr, val):
    return f"wr(12'h{addr:03x},32'h{val:08x});\n"
def ck(addr, val):
    return f"ck(12'h{addr:03x},32'h{val:08x});\n"
def words(data):
    return [int.from_bytes(data[i:i+4], "little") for i in range(0, len(data), 4)]
def job(mode, ch, seed, data):
    err, out, crc = process(mode, ch, seed, data)
    s = wr(4,2) + wr(12,mode) + wr(16,ch) + wr(20,seed) + wr(24,len(data))
    s += "".join(wr(0x100+4*i, v) for i,v in enumerate(words(data)))
    s += wr(4,1) + ck(8,1) + ck(0x300,0)
    # Invalid config may finish immediately, so test ignored writes only
    # on a job long enough to stay busy during the extra write.
    if len(data) >= 10 and not err:
        s += wr(24,12345) + ck(24,len(data))
    s += "finish_job;\n"
    s += ck(8,6 if err else 2) + ck(0x24,len(out)) + ck(0x28,crc) + ck(0x2c,err)
    s += "".join(ck(0x300+4*i,v) for i,v in enumerate(words(out)))
    if len(out)<257:
        s += ck(0x300+4*len(words(out)),0)
    s += ck(0x20,1) + "if(irq) $fatal(1,\"masked IRQ\");\n"
    s += wr(0x1c,1) + "if(!irq) $fatal(1,\"missing IRQ\");\n"
    s += wr(0x20,0) + "if(!irq) $fatal(1,\"W1C zero\");\n"
    s += wr(0x20,1) + "if(irq) $fatal(1,\"stuck IRQ\");\n" + ck(8,6 if err else 2)
    return s

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument("--generate-only",action="store_true")
    args=parser.parse_args()
    rng=random.Random(2026)
    build=ROOT/"build"; build.mkdir(exist_ok=True)
    cases=[]
    for ch in range(40):
        for n in (0,1,3,4,31,257):
            p=rng.randbytes(n); seed=rng.randrange(1<<24)
            frame=process(0,ch,seed,p)[1]
            cases.extend([(0,ch,seed,p),(1,ch,seed,frame),
                          (1,ch,seed,bytes([frame[0]^1])+frame[1:])])
    for ch in (0, 37, 39):
        frame=process(0,ch,0x555555,b"xyz")[1]
        cases.append((1,ch,0x555555,frame[:-1]+bytes([frame[-1]^1])))
    cases.extend([(0,40,0,b""),(0,0,1<<24,b""),(2,0,0,b""),(1,0,0,b"xx"),(0,0,0,bytes(258))])
    tb=build/"tb_core.sv"
    tb.write_text(PREFIX+"".join(job(*case) for case in cases)+
                  f'$display("PASS: {len(cases)} RTL jobs"); $finish; end endmodule\n')
    print(f"Generated {len(cases)} checked transactions")
    if not args.generate_only:
        subprocess.run(["iverilog","-g2012","-Wall","-s","tb","-o",str(build/"tb_core"),
                        str(ROOT/"rtl/blepkt_core.v"),str(tb)],check=True)
        subprocess.run(["vvp",str(build/"tb_core")],check=True)
if __name__=="__main__":
    main()
