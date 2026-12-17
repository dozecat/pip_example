`timescale 1ns / 1ps
// Example 4: 3-stage pipeline with per-stage valid/ready handshake

module pipe_example4 (
    input  wire       axis_rst,
    input  wire       axis_clk,
    input  wire [7:0] s_tdata,
    input  wire       s_tvalid,
    output wire       s_tready,
    output wire [7:0] m_tdata,
    output wire       m_tvalid,
    input  wire       m_tready
);
    reg [7:0] s0_data /* verilator public_flat_rw */;
    reg       s0_valid /* verilator public_flat_rw */;
    reg [7:0] s1_data /* verilator public_flat_rw */;
    reg       s1_valid /* verilator public_flat_rw */;
    reg [7:0] s2_data /* verilator public_flat_rw */;
    reg       s2_valid /* verilator public_flat_rw */;

    wire  s2_ready /* verilator public_flat_rw */;
    wire  s1_ready /* verilator public_flat_rw */;
    wire  s0_ready /* verilator public_flat_rw */;

    // Each stage accepts upstream data when it is empty or when it is
    // drained this cycle; ready is generated backwards from the output.
    assign s2_ready = (~s2_valid) || m_tready;
    assign s1_ready = (~s1_valid) || s2_ready;
    assign s0_ready = (~s0_valid) || s1_ready;

    assign s_tready = s0_ready;

    always @(posedge axis_clk or posedge axis_rst) begin
        if (axis_rst) begin
            s0_valid <= 1'b0;
            s1_valid <= 1'b0;
            s2_valid <= 1'b0;
        end else begin
            if (s0_ready) begin
                s0_valid <= s_tvalid;
                s0_data  <= s_tdata;
            end
            if (s1_ready) begin
                s1_valid <= s0_valid;
                s1_data  <= s0_data;
            end
            if (s2_ready) begin
                s2_valid <= s1_valid;
                s2_data  <= s1_data;
            end
        end
    end

    assign m_tvalid = s2_valid;
    assign m_tdata  = s2_data;

endmodule
