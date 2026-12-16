`timescale 1ns/1ps
module tb_axi;
reg s_axi_aclk=0, s_axi_aresetn=0;
always #5 s_axi_aclk=~s_axi_aclk;
reg [11:0] s_axi_awaddr=0,s_axi_araddr=0;
reg [2:0] s_axi_awprot=0,s_axi_arprot=0;
reg s_axi_awvalid=0,s_axi_wvalid=0,s_axi_bready=0,s_axi_arvalid=0,s_axi_rready=0;
reg [31:0] s_axi_wdata=0;
reg [3:0] s_axi_wstrb=15;
wire s_axi_awready,s_axi_wready,s_axi_bvalid,s_axi_arready,s_axi_rvalid,irq;
wire [1:0] s_axi_bresp,s_axi_rresp;
wire [31:0] s_axi_rdata;
blepkt_axi_lite dut(.*);
task aw(input [11:0] a);
begin @(negedge s_axi_aclk); s_axi_awaddr=a; s_axi_awvalid=1;
do @(posedge s_axi_aclk); while(!s_axi_awready);
@(negedge s_axi_aclk); s_axi_awvalid=0; end endtask
task w(input [31:0] d,input [3:0] strb);
begin @(negedge s_axi_aclk); s_axi_wdata=d; s_axi_wstrb=strb; s_axi_wvalid=1;
do @(posedge s_axi_aclk); while(!s_axi_wready);
@(negedge s_axi_aclk); s_axi_wvalid=0; end endtask
task b(input [1:0] expected);
begin wait(s_axi_bvalid); repeat(3) begin @(negedge s_axi_aclk);
if (!s_axi_bvalid || s_axi_bresp !== expected || s_axi_awready || s_axi_wready)
$fatal(1,"B not held"); end
s_axi_bready=1; @(negedge s_axi_aclk); s_axi_bready=0;
end endtask
task wr(input [11:0] a,input [31:0] d);
begin fork aw(a); w(d,15); join b(0); end endtask
task rd(input [11:0] a,input [31:0] d,input [1:0] resp);
begin @(negedge s_axi_aclk); s_axi_araddr=a; s_axi_arvalid=1;
do @(posedge s_axi_aclk); while(!s_axi_arready);
@(negedge s_axi_aclk); s_axi_arvalid=0; s_axi_araddr=12'h02c;
repeat(3) begin @(negedge s_axi_aclk);
if (!s_axi_rvalid || s_axi_rdata !== d || s_axi_rresp !== resp)
$fatal(1,"R failed at %h expected %h got %h",a,d,s_axi_rdata); end
s_axi_rready=1; @(negedge s_axi_aclk); s_axi_rready=0; end endtask
initial begin
repeat(3) @(negedge s_axi_aclk); s_axi_aresetn=1;
rd(0,32'h42500101,0);
aw(12'h010); repeat(4) @(negedge s_axi_aclk); w(37,15); b(0);
w(5,15); repeat(4) @(negedge s_axi_aclk); aw(12'h018); b(0);
rd(12'h010,37,0); rd(12'h018,5,0);
aw(12'h010); w(9,1); b(2); rd(12'h010,37,0);
aw(12'h011); w(9,15); b(2); rd(12'h011,0,2);
wr(12'h100,32'h4c420300); wr(12'h104,32'h45);
wr(12'h01c,1); wr(12'h004,1);
wait(irq); rd(12'h008,2,0); rd(12'h028,32'h945073,0);
rd(12'h300,32'hed15d18d,0); rd(12'h304,32'h7e6c8e78,0);
wr(12'h020,1); if(irq) $fatal(1,"IRQ stuck");
aw(12'h010); @(negedge s_axi_aclk); s_axi_aresetn=0;
repeat(2) @(negedge s_axi_aclk); s_axi_aresetn=1;
rd(12'h010,0,0);
wr(12'h010,23); rd(12'h010,23,0);
$display("PASS: AXI address/data decoupling, backpressure, strobes, alignment, reset and result");
$finish; end
initial begin #100000; $fatal(1,"AXI timeout"); end
endmodule
