// Example 2a: only the input (s0_valid) is gated by s_tready; the upper
// pipeline stages still shift every clock.  Same ready pattern as example2,
// but packets are overwritten/lost while the sink is busy.
#include "Vpipe_example2a_tb.h"
#include "verilated.h"
#include "verilated_vcd_c.h"
#include "axis.hpp"
#include "axis_connect.hpp"
#include <cstdio>
#include <vector>

using AXIS = axis_ptr<8, 8, 1, 1>;

static bool sink_ready(int cycle) {
    if (cycle < 8) return true;
    return ((cycle - 8) % 8) < 5;
}

int main(int argc, char** argv) {
    Verilated::commandArgs(argc, argv);
    Verilated::traceEverOn(true);

    Vpipe_example2a_tb top;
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

    for (int tick = 1; tick <= 200; ++tick) {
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
            top.m_tready = sink_ready(cycle + 1);
        }

        top.eval();
        vcd.dump(tick);
    }

    // The accepted values show the failure this example is meant to demonstrate.
    const std::vector<uint8_t> expected = {
        0, 1, 2, 3, 7, 8, 12, 13
    };
    bool ok = (sent == 16 && recv == 8 && received == expected);
    std::printf("example2a: sent=%d recv=%d lost=%d %s\n",
                sent, recv, sent - recv, ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
