/******************************************************************************
 * Copyright (C) 2025 dozecat. All rights reserved.
 * SPDX-License-Identifier: MIT
 *
 * @file        pipe_example0_test.cpp
 * @brief       Example 0: valid-only pipeline, no backpressure; receiver busy 3 cycles
 *              => 3 beats are lost (0x05, 0x06, 0x07)
 * @see         https://github.com/dozecat/vaxivip
 *
 * @details     Verilator C++ TB using the vaxivip AXI4-Stream BFM.
 *              Same DUT as Example 1, but the sink deasserts tready for cycles 13..15.
 *              Since the pipeline has no backpressure, the sender never stalls and
 *              0x05/0x06/0x07 vanish: only 13 of 16 beats are accepted.
 *              Top level is the HDL wrapper `pipe_example0_tb`, which packs
 *              `pipe_example0` into a full AXI4-Stream interface.
 *              Emits waveform.vcd and trace.json (animation source).
 ******************************************************************************/

#include "Vpipe_example0_tb.h"
#include "verilated.h"
#include "verilated_vcd_c.h"
#include <svdpi.h>
#include <iostream>
#include <iomanip>
#include <fstream>
#include <vector>
#include <string>
#include "axis_ptr.hpp"
#include "axis.hpp"

using AXIS = axis_ptr<8, 8, 1, 1>;

static const int STAGE_N = 3;
static const int DW      = 8;

static void pipe_connect(AXIS& s, AXIS& m, Vpipe_example0_tb* top) {
    s.tdata  = &(top->s_tdata);
    s.tkeep  = &(top->s_tkeep);
    s.tstrb  = &(top->s_tstrb);
    s.tid    = &(top->s_tid);
    s.tdest  = &(top->s_tdest);
    s.tuser  = &(top->s_tuser);
    s.tlast  = &(top->s_tlast);
    s.tvalid = &(top->s_tvalid);
    s.tready = &(top->s_tready);

    m.tdata  = &(top->m_tdata);
    m.tkeep  = &(top->m_tkeep);
    m.tstrb  = &(top->m_tstrb);
    m.tid    = &(top->m_tid);
    m.tdest  = &(top->m_tdest);
    m.tuser  = &(top->m_tuser);
    m.tlast  = &(top->m_tlast);
    m.tvalid = &(top->m_tvalid);
    m.tready = &(top->m_tready);
}

int main(int argc, char** argv) {
    Verilated::commandArgs(argc, argv);
    Verilated::traceEverOn(true);

    Vpipe_example0_tb* top = new Vpipe_example0_tb;
    VerilatedVcdC* tfp = new VerilatedVcdC;

    AXIS axis_in_ptr, axis_out_ptr;
    pipe_connect(axis_in_ptr, axis_out_ptr, top);
    if (!axis_in_ptr.check() || !axis_out_ptr.check()) {
        std::cerr << "axis ptr connection failed!" << std::endl;
        return -1;
    }

    axis_master<8, 8, 1, 1> axis_mst(axis_in_ptr);
    axis_slave<8, 8, 1, 1>  axis_slv(axis_out_ptr);

    top->trace(tfp, 100);
    tfp->open("waveform.vcd");

    top->axis_clk = 0;
    top->axis_rst = 1;           // active-high reset, released at tick 5
    // Receiver (sink) is busy for exactly 3 cycles: 13, 14, 15.
    auto sink_busy = [](int cycle) { return cycle >= 13 && cycle <= 15; };
    axis_slv.set_tready(true);   // initial state before cycle 13

    uint64_t tick_count = 0, clock_count = 0;
    const uint64_t max_ticks = 120;
    const int PKT_LEN = 16;
    bool sent = false;

    int send_hs = 0, recv_hs = 0;
    std::vector<uint8_t> accepted;     // beats accepted on the waveform (m_valid && m_ready)

    std::ofstream js("trace.json");
    js << "{\n";
    js << "  \"title\": \"Example 0: no backpressure, receiver busy 3 cycles (0x05-0x07 lost)\",\n";
    js << "  \"stage\": " << STAGE_N << ",\n";
    js << "  \"dw\": " << DW << ",\n";
    js << "  \"cycles\": [\n";

    bool first_cycle = true;

    std::cout << "=== Example 0: no backpressure, receiver busy for 3 cycles ===\n";
    std::cout << "STAGE=3, payload=0.." << PKT_LEN - 1 << "\n\n";

    while (!Verilated::gotFinish() && tick_count < max_ticks) {
        top->axis_clk = !top->axis_clk;
        tick_count++;
        if (tick_count == 5) top->axis_rst = 0;

        if (top->axis_clk) {
            // clock_count has not been incremented yet for this edge: upcoming cycle = clock_count + 1
            axis_slv.set_tready(!sink_busy((int)clock_count + 1));
            axis_mst.update_input();
            axis_slv.update_input();
        }
        top->eval();

        if (top->axis_clk) {
            clock_count++;

            if (!sent && clock_count == 5) {
                std::vector<uint8_t> data(PKT_LEN);
                for (int i = 0; i < PKT_LEN; i++) data[i] = static_cast<uint8_t>(i);
                axis_mst.send(data, 0);
                std::cout << "[cycle " << clock_count << "] send packet len=" << PKT_LEN << "\n";
                sent = true;
            }

            bool sv = *(axis_in_ptr.tvalid);
            bool sr = *(axis_in_ptr.tready);
            bool mv = *(axis_out_ptr.tvalid);
            bool mr = *(axis_out_ptr.tready);
            uint8_t sd = *(axis_in_ptr.tdata);
            uint8_t md = *(axis_out_ptr.tdata);

            if (sv && sr) send_hs++;
            if (mv && mr) recv_hs++;
            if (mv && mr) accepted.push_back(md);

            if (clock_count >= 3 && clock_count <= 30) {
                std::cout << "c" << std::setw(2) << clock_count
                          << " | s_v=" << (int)sv << " s_r=" << (int)sr
                          << " s_d=" << (int)sd
                          << " || m_v=" << (int)mv << " m_r=" << (int)mr
                          << " m_d=" << (int)md << "\n";
            }

            if (!first_cycle) js << ",\n";
            first_cycle = false;
            js << "    {\"cycle\":" << clock_count
               << ",\"s_valid\":" << (int)sv
               << ",\"s_ready\":" << (int)sr
               << ",\"s_data\":"  << (int)sd
               << ",\"m_valid\":" << (int)mv
               << ",\"m_ready\":" << (int)mr
               << ",\"m_data\":"  << (int)md
               << ",\"stages\":[";
            for (int i = 0; i < STAGE_N; i++) {
                if (i) js << ",";
                bool v = ((top->dbg_vld >> i) & 1) != 0;
                uint8_t d = static_cast<uint8_t>((top->dbg_dat >> (i * DW)) & 0xFF);
                js << "{\"v\":" << (int)v << ",\"d\":" << (int)d << "}";
            }
            js << "]}";


            axis_mst.update_output();
            axis_slv.set_tready(!sink_busy((int)clock_count + 1));  // readiness for the next cycle
            axis_slv.update_output();
        }
        top->eval();
        tfp->dump(tick_count);
    }

    js << "\n  ]\n}\n";
    js.close();
    tfp->close();
    delete tfp;
    delete top;

    std::cout << "\n=== Summary ===\n";
    std::cout << "send handshakes : " << send_hs << "\n";
    std::cout << "recv handshakes : " << recv_hs << "\n";
    std::cout << "recv bytes      : " << accepted.size() << "\n";
    // No backpressure: the sender sees s_tready=1 every beat and sends all 16.
    // The busy receiver only accepts 13: {0x00..0x04, 0x08..0x0F}; 0x05,0x06,0x07 are lost.
    std::vector<uint8_t> expect = {0,1,2,3,4,8,9,10,11,12,13,14,15};
    bool ok = (accepted == expect) && (send_hs == 16) && (recv_hs == 13);
    std::cout << "accepted (trace): ";
    for (auto b : accepted) std::cout << std::hex << std::setw(2) << std::setfill('0') << (int)b << " ";
    std::cout << std::dec << "\n";
    std::cout << "lost beats      : " << (send_hs - recv_hs) << " (expected 3: 0x05, 0x06, 0x07)\n";
    std::cout << "scenario check  : " << (ok ? "PASS" : "FAIL") << " (16 sent / 13 accepted / 3 lost)\n";
    std::cout << "outputs: waveform.vcd, trace.json\n";
    return ok ? 0 : 1;
}
