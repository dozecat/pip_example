`timescale 1ns / 1ps
// HDL wrapper for Example 4: exposes the minimal DUT as a full AXI4-Stream
// interface. Each sideband stage uses the matching DUT stage's ready signal
// as its enable.

module pipe_example4b_tb (
    input  wire       axis_rst,
    input  wire       axis_clk,

    input  wire [7:0] s_tdata,
    input  wire       s_tkeep,
    input  wire       s_tstrb,
    input  wire [7:0] s_tid,
    input  wire       s_tdest,
    input  wire       s_tuser,
    input  wire       s_tlast,
    input  wire       s_tvalid,
    output wire       s_tready,

    output wire [7:0] m_tdata,
    output wire       m_tkeep,
    output wire       m_tstrb,
    output wire [7:0] m_tid,
    output wire       m_tdest,
    output wire       m_tuser,
    output wire       m_tlast,
    output wire       m_tvalid,
    input  wire       m_tready,

    output wire [2:0]       dbg_vld,
    output wire [23:0]  dbg_dat,
    output wire [2:0]       dbg_rdy
);
    pipe_example4 u_dut (
        .axis_rst (axis_rst),
        .axis_clk (axis_clk),
        .s_tdata  (s_tdata),
        .s_tvalid (s_tvalid),
        .s_tready (s_tready),
        .m_tdata  (m_tdata),
        .m_tvalid (m_tvalid),
        .m_tready (m_tready)
    );

    reg       s0_keep, s1_keep, s2_keep;
    reg       s0_strb, s1_strb, s2_strb;
    reg [7:0] s0_tid, s1_tid, s2_tid;
    reg       s0_dest, s1_dest, s2_dest;
    reg       s0_user, s1_user, s2_user;
    reg       s0_last, s1_last, s2_last;

    // Same enables as the DUT data registers (ready only, not valid && ready).
    wire fire0 = u_dut.s0_ready;
    wire fire1 = u_dut.s1_ready;
    wire fire2 = u_dut.s2_ready;

    always @(posedge axis_clk or posedge axis_rst) begin
        if (axis_rst) begin
            s0_keep <= 1'b0; s1_keep <= 1'b0; s2_keep <= 1'b0;
            s0_strb <= 1'b0; s1_strb <= 1'b0; s2_strb <= 1'b0;
            s0_tid  <= 8'd0; s1_tid  <= 8'd0; s2_tid  <= 8'd0;
            s0_dest <= 1'b0; s1_dest <= 1'b0; s2_dest <= 1'b0;
            s0_user <= 1'b0; s1_user <= 1'b0; s2_user <= 1'b0;
            s0_last <= 1'b0; s1_last <= 1'b0; s2_last <= 1'b0;
        end else begin
            if (fire0) begin
                s0_keep <= s_tkeep;  s0_strb <= s_tstrb;  s0_tid <= s_tid;
                s0_dest <= s_tdest;  s0_user <= s_tuser;  s0_last <= s_tlast;
            end
            if (fire1) begin
                s1_keep <= s0_keep;  s1_strb <= s0_strb;  s1_tid <= s0_tid;
                s1_dest <= s0_dest;  s1_user <= s0_user;  s1_last <= s0_last;
            end
            if (fire2) begin
                s2_keep <= s1_keep;  s2_strb <= s1_strb;  s2_tid <= s1_tid;
                s2_dest <= s1_dest;  s2_user <= s1_user;  s2_last <= s1_last;
            end
        end
    end

    assign m_tkeep = s2_keep;
    assign m_tstrb = s2_strb;
    assign m_tid   = s2_tid;
    assign m_tdest = s2_dest;
    assign m_tuser = s2_user;
    assign m_tlast = s2_last;

    // Debug tap: bit 0 is stage 0, bit 2 is stage 2.
    assign dbg_vld = {u_dut.s2_valid, u_dut.s1_valid, u_dut.s0_valid};
    assign dbg_dat = {u_dut.s2_data,  u_dut.s1_data,  u_dut.s0_data};
    assign dbg_rdy = {u_dut.s2_ready, u_dut.s1_ready, u_dut.s0_ready};

endmodule
