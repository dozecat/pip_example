// Example 1: valid-only 3-stage pipeline, no backpressure -> 16 in, 16 out.
#include "Vpipe_example1_tb.h"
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

    Vpipe_example1_tb top;
    VerilatedVcdC vcd;
    top.trace(&vcd, 99);
    vcd.open("waveform.vcd");

    AXIS src_port;
    connect_source(top, src_port);
    axis_master<8, 8, 1, 1> src(src_port);
    src.log.quiet = true;                       // print only the final result

    top.axis_clk = 0;
    top.axis_rst = 1;
    top.m_tready = 1;                           // sink is always ready

    std::vector<uint8_t> packet = counting_packet(16);
    std::vector<uint8_t> received;
    int cycle = 0, sent = 0, recv = 0;

    for (int tick = 1; tick <= 120; ++tick) {
        top.axis_clk = !top.axis_clk;
        if (tick == 5) top.axis_rst = 0;

        if (top.axis_clk) {
            ++cycle;
            src.update_input();      // sample tready before the rising edge

            // valid && ready at this edge means one beat transfers.
            if (top.s_tvalid && top.s_tready) ++sent;
            if (top.m_tvalid && top.m_tready) {
                ++recv;
                received.push_back(top.m_tdata);
            }
        }
        top.eval();                  // rising edge

        if (top.axis_clk) {
            if (cycle == 5) src.send(packet);
            src.update_output();      // drive the next source beat
        }

        top.eval();
        vcd.dump(tick);
    }

    bool ok = (sent == 16 && recv == 16 && received == packet);
    std::printf("example1: sent=%d recv=%d data_intact=%s\n",
                sent, recv, ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
