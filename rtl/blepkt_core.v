// SPDX-License-Identifier: GPL-2.0-or-later
// Single-clock register core, one payload or CRC byte processed per cycle.
module blepkt_core (
    input wire clk, input wire rst_n,
    input wire wr_en, input wire [11:0] wr_addr, input wire [31:0] wr_data,
    input wire [11:0] rd_addr, output reg [31:0] rd_data,
    output wire irq
);
    localparam IDLE=0, VALIDATE=1, PAYLOAD=2, TRAILER=3;
    reg [1:0] state;
    reg [31:0] status, mode, channel, seed, len, out_len, error_code;
    reg irq_enable, pending;
    reg [23:0] crc;
    reg [6:0] whitener;
    reg [8:0] index, pdu_len;
    reg [1:0] trailer_idx;
    reg mismatch;
    reg [7:0] in_mem [0:259];
    reg [7:0] out_mem [0:259];

    function [23:0] crc_byte;
        input [23:0] old;
        input [7:0] b;
        reg [23:0] c;
        integer k;
        begin
            c = old;
            for (k=0; k<8; k=k+1)
                c = {c[22:0],1'b0} ^ ((c[23]^b[k]) ? 24'h00065b : 24'b0);
            crc_byte = c;
        end
    endfunction

    // Return concatenated new LFSR and whitened byte.
    function [14:0] whiten_byte;
        input [6:0] old;
        input [7:0] b;
        reg [6:0] w;
        reg [7:0] result;
        integer k;
        begin
            w = old;
            for (k=0; k<8; k=k+1) begin
                result[k] = b[k] ^ w[0];
                w = (w >> 1) ^ (w[0] ? 7'h44 : 7'b0);
            end
            whiten_byte = {w,result};
        end
    endfunction

    function [7:0] reverse_byte;
        input [7:0] b;
        integer k;
        begin
            for (k=0; k<8; k=k+1)
                reverse_byte[k] = b[7-k];
        end
    endfunction

    wire [7:0] expected_crc = reverse_byte(trailer_idx == 0 ? crc[23:16] :
                                           trailer_idx == 1 ? crc[15:8] : crc[7:0]);
    // Guard dynamic memory indices in idle/invalid states.
    wire [8:0] mem_index = state == TRAILER ? pdu_len + {7'b0,trailer_idx} : index;
    wire [7:0] source_byte = mem_index < 260 ? in_mem[mem_index] : 8'b0;
    wire [7:0] white_input = (state == TRAILER && mode == 0) ? expected_crc : source_byte;
    wire [14:0] white_result = whiten_byte(whitener, white_input);
    wire [7:0] plain = mode == 0 ? source_byte : white_result[7:0];

    assign irq = irq_enable & pending;

    integer r;
    always @* begin
        rd_data = 0;
        if (rd_addr[1:0] == 0) begin
            case (rd_addr)
                12'h000: rd_data = 32'h42500101;
                12'h008: rd_data = status;
                12'h00c: rd_data = mode;
                12'h010: rd_data = channel;
                12'h014: rd_data = seed;
                12'h018: rd_data = len;
                12'h01c: rd_data = {31'b0,irq_enable};
                12'h020: rd_data = {31'b0,pending};
                12'h024: rd_data = out_len;
                12'h028: rd_data = (status[0] ? 32'b0 : {8'b0,crc});
                12'h02c: rd_data = error_code;
                default: begin
                    if (rd_addr >= 12'h300 && rd_addr <= 12'h400 && status == 2)
                        for (r=0; r<4; r=r+1)
                            if ((rd_addr-12'h300+r) < out_len)
                                rd_data[r*8 +: 8] = out_mem[rd_addr-12'h300+r];
                end
            endcase
        end
    end

    integer w;
    always @(posedge clk) begin
        if (!rst_n || (wr_en && wr_addr == 12'h004 && wr_data[1])) begin
            state <= IDLE;
            status <= 0; mode <= 0; channel <= 0; seed <= 32'h555555;
            len <= 0; out_len <= 0; crc <= 0; error_code <= 0;
            irq_enable <= 0; pending <= 0; whitener <= 0;
            index <= 0; pdu_len <= 0; trailer_idx <= 0; mismatch <= 0;
        end else begin
            if (wr_en && wr_addr[1:0] == 0) begin
                if (wr_addr == 12'h01c) irq_enable <= wr_data[0];
                else if (wr_addr == 12'h020 && wr_data[0]) pending <= 0;
                else if (!status[0]) begin
                    case (wr_addr)
                        12'h004: if (wr_data[0]) begin
                            status <= 1; pending <= 0; out_len <= 0;
                            crc <= 0; error_code <= 0; state <= VALIDATE;
                        end
                        12'h00c: mode <= wr_data;
                        12'h010: channel <= wr_data;
                        12'h014: seed <= wr_data;
                        12'h018: len <= wr_data;
                        default:
                            if (wr_addr >= 12'h100 && wr_addr <= 12'h200)
                                for (w=0; w<4; w=w+1)
                                    in_mem[wr_addr-12'h100+w] <= wr_data[w*8 +: 8];
                    endcase
                end
            end
            // Terminal assignments below W1C ensure completion wins a same-cycle ACK.
            case (state)
                VALIDATE: begin
                    if (mode > 1 || channel > 39 || seed > 32'hffffff ||
                        (mode == 0 && len > 257) ||
                        (mode == 1 && (len < 3 || len > 260))) begin
                        error_code <= 1; status <= 6; pending <= 1;
                        state <= IDLE;
                    end else begin
                        crc <= seed[23:0];
                        whitener <= {1'b1,channel[5:0]};
                        pdu_len <= mode == 0 ? len[8:0] : len[8:0] - 9'd3;
                        index <= 0; trailer_idx <= 0; mismatch <= 0;
                        state <= PAYLOAD;
                    end
                end
                PAYLOAD: begin
                    if (index == pdu_len) state <= TRAILER;
                    else begin
                        crc <= crc_byte(crc,plain);
                        whitener <= white_result[14:8];
                        out_mem[index] <= mode == 0 ? white_result[7:0] : plain;
                        index <= index + 1'b1;
                    end
                end
                TRAILER: begin
                    whitener <= white_result[14:8];
                    if (mode == 0) out_mem[mem_index] <= white_result[7:0];
                    else if (white_result[7:0] != expected_crc) mismatch <= 1;
                    if (trailer_idx == 2) begin
                        if (mode == 1 && (mismatch || white_result[7:0] != expected_crc)) begin
                            status <= 6; error_code <= 2; out_len <= 0;
                        end else begin
                            status <= 2; error_code <= 0;
                            out_len <= mode == 0 ? {23'b0,pdu_len}+3 : {23'b0,pdu_len};
                        end
                        pending <= 1; state <= IDLE;
                    end else trailer_idx <= trailer_idx + 1'b1;
                end
                default: ;
            endcase
        end
    end
endmodule
