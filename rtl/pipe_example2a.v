`timescale 1ns / 1ps
// Example 2a: 3-stage pipeline with combinational ready passthrough

module pipe_example2a (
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
    reg [7:0] s1_data /* verilator public_flat_rw */;
    reg [7:0] s2_data /* verilator public_flat_rw */;
    reg       s0_valid /* verilator public_flat_rw */;
    reg       s1_valid /* verilator public_flat_rw */;
    reg       s2_valid /* verilator public_flat_rw */;

    assign s_tready = m_tready;

    always @(posedge axis_clk or posedge axis_rst) begin
        if (axis_rst) begin
            s0_valid <= 1'b0;
            s1_valid <= 1'b0;
            s2_valid <= 1'b0;
        end else begin
            // Only the input is gated by ready: the pipeline itself still shifts every clock.
            s0_valid <= s_tvalid && s_tready;
            s0_data  <= s_tdata;

            s1_valid <= s0_valid;
            s1_data  <= s0_data;

            s2_valid <= s1_valid;
            s2_data  <= s1_data;
        end
    end

    assign m_tvalid = s2_valid;
    assign m_tdata  = s2_data;

endmodule
