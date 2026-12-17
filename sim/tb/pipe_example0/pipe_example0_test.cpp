// Example 0: no backpressure, sink busy for 3 cycles -> 0x05, 0x06, 0x07 lost.
#include "Vpipe_example0_tb.h"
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

    Vpipe_example0_tb top;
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
            top.m_tready = !(cycle + 1 >= 14 && cycle + 1 <= 16);
        }

        top.eval();
        vcd.dump(tick);
    }

    const std::vector<uint8_t> expected = {
        0, 1, 2, 3, 4, 8, 9, 10, 11, 12, 13, 14, 15
    };
    bool ok = (sent == 16 && recv == 13 && received == expected);
    std::printf("example0: sent=%d recv=%d lost=%d %s\n",
                sent, recv, sent - recv, ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
