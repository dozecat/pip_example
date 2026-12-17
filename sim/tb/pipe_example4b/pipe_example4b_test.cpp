// Example 4b: per-stage ready absorbs a bubble while s2 is blocked.
// After c10 the pipe is [empty, empty, 0x02] and m_ready=0.
// c11: 0x03 enters s0 (s1_ready=1); c12: 0x04 enters s0, 0x03 enters s1.
#include "Vpipe_example4b_tb.h"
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

    Vpipe_example4b_tb top;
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

    for (int tick = 1; tick <= 200; ++tick) {
        top.axis_clk = !top.axis_clk;
        if (tick == 5) top.axis_rst = 0;

        if (top.axis_clk) src.update_input();
        top.eval();

        if (top.axis_clk) {
            ++cycle;
            if (cycle == 5) src.send(std::vector<uint8_t>{0, 1, 2});
            if (cycle == 10) src.send(std::vector<uint8_t>{3, 4, 5, 6, 7, 8, 9, 10});

            src.update_output();
            top.m_tready = (cycle + 1 <= 10);   // busy from cycle 11 onward
        }

        top.eval();
        vcd.dump(tick);
    }

    int s0 = (top.dbg_dat >> 0) & 0xFF;
    int s1 = (top.dbg_dat >> 8) & 0xFF;
    int s2 = (top.dbg_dat >> 16) & 0xFF;
    bool ok = (top.dbg_vld == 7) && s0 == 4 && s1 == 3 && s2 == 2;

    std::printf("example4b: final [s0=0x%02X s1=0x%02X s2=0x%02X] %s\n",
                s0, s1, s2, ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
