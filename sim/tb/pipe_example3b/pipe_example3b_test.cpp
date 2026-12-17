// Example 3b: output-gated pipeline with only s2 full and s0/s1 empty.
// m_ready stays 0 (from cycle 11), so pipe_en=0 and the new packet waits:
// the two empty slots cannot be used.
#include "Vpipe_example3b_tb.h"
#include "verilated.h"
#include "verilated_vcd_c.h"
#include "axis.hpp"
#include "axis_connect.hpp"
#include <cstdio>
#include <vector>

using AXIS = axis_ptr<8, 8, 1, 1>;

int main(int argc, char** argv) {
    Verilated::commandArgs(argc, argv);
    Verilated::traceEverOn(true);

    Vpipe_example3b_tb top;
    VerilatedVcdC vcd;
    top.trace(&vcd, 99);
    vcd.open("waveform.vcd");

    AXIS src_port;
    connect_source(top, src_port);
    axis_master<8, 8, 1, 1> src(src_port);
    src.log.quiet = true;

    top.axis_clk = 0;
    top.axis_rst = 1;
    top.m_tready = 1;

    int cycle = 0;

    for (int tick = 1; tick <= 240; ++tick) {
        top.axis_clk = !top.axis_clk;
        if (tick == 5) top.axis_rst = 0;

        if (top.axis_clk) src.update_input();
        top.eval();

        if (top.axis_clk) {
            ++cycle;
            if (cycle == 5) src.send(std::vector<uint8_t>{0, 1, 2});
            if (cycle == 10) src.send(std::vector<uint8_t>{3, 4, 5, 6});

            src.update_output();
            top.m_tready = (cycle + 1 <= 10);   // busy from cycle 11 onward
        }

        top.eval();
        vcd.dump(tick);
    }

    int s0 = (top.dbg_dat >> 0) & 0xFF;
    int s1 = (top.dbg_dat >> 8) & 0xFF;
    bool ok = (top.dbg_vld == 4) && ((top.dbg_dat >> 16) & 0xFF) == 0x02
              && top.s_tvalid && !top.s_tready;

    std::printf("example3b: valid=%d s2=0x%02X, waiting 0x%02X %s\n",
                (int)top.dbg_vld, (top.dbg_dat >> 16) & 0xFF,
                (int)top.s_tdata, ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
