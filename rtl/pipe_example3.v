`timescale 1ns / 1ps
// Example 3: output-gated pipeline — “出口放行”
//
// 只看出口这一级：
//   pipe_en = (s2 空着) || (m_tready = 1  // 下游这一拍就把 s2 的数取走)
// 只要 pipe_en=1，三级寄存器一起往前走，发送端也可以塞进新数。
// s2 有数且 m_tready=0 时，整条线一起停（不数前面还有几个空位）。
//
// 所以它可以“挤走起始气泡”：s2 还空着时，哪怕下游 busy，上游也能继续往里灌。

module pipe_example3 (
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
    wire        pipe_en /* verilator public_flat_rw */;

    // 出口放行：只数 s2 空不空，不看流水线里还有几个空位。
    assign pipe_en  = (~s2_valid) || m_tready;
    assign s_tready = pipe_en;

    always @(posedge axis_clk or posedge axis_rst) begin
        if (axis_rst) begin
            s0_valid <= 1'b0;
            s1_valid <= 1'b0;
            s2_valid <= 1'b0;
        end else if (pipe_en) begin
            s0_valid <= s_tvalid;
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
