// SPDX-License-Identifier: GPL-2.0-or-later
// One outstanding write and one outstanding read. AW/W are independent.
module blepkt_axi_lite (
    (* X_INTERFACE_INFO = "xilinx.com:signal:clock:1.0 S_AXI_CLK CLK" *)
    (* X_INTERFACE_PARAMETER = "ASSOCIATED_BUSIF S_AXI, ASSOCIATED_RESET s_axi_aresetn" *)
    input wire s_axi_aclk,
    (* X_INTERFACE_INFO = "xilinx.com:signal:reset:1.0 S_AXI_RESET RST" *)
    (* X_INTERFACE_PARAMETER = "POLARITY ACTIVE_LOW" *)
    input wire s_axi_aresetn,
    input wire [11:0] s_axi_awaddr,
    input wire [2:0] s_axi_awprot,
    input wire s_axi_awvalid, output wire s_axi_awready,
    input wire [31:0] s_axi_wdata,
    input wire [3:0] s_axi_wstrb,
    input wire s_axi_wvalid, output wire s_axi_wready,
    output reg [1:0] s_axi_bresp,
    output reg s_axi_bvalid, input wire s_axi_bready,
    input wire [11:0] s_axi_araddr,
    input wire [2:0] s_axi_arprot,
    input wire s_axi_arvalid, output wire s_axi_arready,
    output reg [31:0] s_axi_rdata,
    output reg [1:0] s_axi_rresp,
    output reg s_axi_rvalid, input wire s_axi_rready,
    (* X_INTERFACE_INFO = "xilinx.com:signal:interrupt:1.0 irq INTERRUPT" *)
    (* X_INTERFACE_PARAMETER = "SENSITIVITY LEVEL_HIGH" *)
    output wire irq
);
    reg aw_stored, w_stored;
    reg [11:0] addr_hold;
    reg [31:0] data_hold;
    reg [3:0] strb_hold;
    wire commit = aw_stored && w_stored && !s_axi_bvalid;
    wire good_write = addr_hold[1:0] == 0 && strb_hold == 4'hf;
    wire [31:0] core_read;
    assign s_axi_awready = s_axi_aresetn && !aw_stored && !s_axi_bvalid;
    assign s_axi_wready = s_axi_aresetn && !w_stored && !s_axi_bvalid;
    assign s_axi_arready = s_axi_aresetn && !s_axi_rvalid;

    blepkt_core core (
        .clk(s_axi_aclk), .rst_n(s_axi_aresetn),
        .wr_en(commit && good_write), .wr_addr(addr_hold), .wr_data(data_hold),
        .rd_addr(s_axi_araddr), .rd_data(core_read), .irq(irq)
    );

    always @(posedge s_axi_aclk) begin
        if (!s_axi_aresetn) begin
            aw_stored <= 0; w_stored <= 0;
            addr_hold <= 0; data_hold <= 0; strb_hold <= 0;
            s_axi_bvalid <= 0; s_axi_bresp <= 0;
            s_axi_rvalid <= 0; s_axi_rdata <= 0; s_axi_rresp <= 0;
        end else begin
            if (s_axi_awready && s_axi_awvalid) begin
                addr_hold <= s_axi_awaddr;
                aw_stored <= 1;
            end
            if (s_axi_wready && s_axi_wvalid) begin
                data_hold <= s_axi_wdata;
                strb_hold <= s_axi_wstrb;
                w_stored <= 1;
            end
            if (commit) begin
                aw_stored <= 0; w_stored <= 0;
                s_axi_bvalid <= 1;
                s_axi_bresp <= good_write ? 2'b00 : 2'b10; // OKAY / SLVERR
            end else if (s_axi_bvalid && s_axi_bready) s_axi_bvalid <= 0;
            if (s_axi_arready && s_axi_arvalid) begin
                s_axi_rvalid <= 1;
                s_axi_rresp <= s_axi_araddr[1:0] == 0 ? 2'b00 : 2'b10;
                s_axi_rdata <= s_axi_araddr[1:0] == 0 ? core_read : 32'b0;
            end else if (s_axi_rvalid && s_axi_rready) s_axi_rvalid <= 0;
        end
    end
endmodule
