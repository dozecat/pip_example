/******************************************************************************
 * Copyright (C) 2025 dozecat. All rights reserved.
 * SPDX-License-Identifier: MIT
 *
 * @file        pipe_example4b_test.cpp
 * @brief       Example 4b: per-stage ready absorbs a bubble while s2 is blocked
 * @details     Same pipe_example4 DUT. Verilator C++ TB:
 *              - c6..c8: first 3 beats (0,1,2) fill pipeline, m_ready=1;
 *              - c9,c10: s_valid=0, m_ready=1 → drain to [empty,empty,0x02];
 *              - c11 onward: m_ready=0, next packet (3,4,5,...) waits at s_valid;
 *              - per-stage ready: r2=0 but r1=1 (s1 empty), r0=1 (s0 empty),
 *                s_tready=1 → 0x03 enters s0; next beat fills the middle bubble.
 *              Emits waveform.vcd and trace.json (animation source).
 ******************************************************************************/

#include "Vpipe_example4b_tb.h"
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

// m_ready: ready through cycle 10, then busy (0) from cycle 11 onward.
static bool slv_ready_pattern(int c) {
    return c <= 10;
}

static void pipe_connect(AXIS& s, AXIS& m, Vpipe_example4b_tb* top) {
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

    Vpipe_example4b_tb* top = new Vpipe_example4b_tb;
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
    axis_slv.set_tready(true);

    uint64_t tick_count = 0, clock_count = 0;
    const uint64_t max_ticks = 200;   // 100 clocks
    const int FIRST_LEN = 3;
    bool sent_first = false, sent_next = false;

    int send_hs = 0, recv_hs = 0;
    int split_cycles = 0;        // cycles where the 4 ready signals differ
    std::vector<uint8_t> recv_bytes;

    std::ofstream js("trace.json");
    js << "{\n";
    js << "  \"title\": \"Example 4b: per-stage ready collapses the bubble\",\n";
    js << "  \"stage\": " << STAGE_N << ",\n";
    js << "  \"dw\": " << DW << ",\n";
    js << "  \"cycles\": [\n";

    bool first_cycle = true;

    std::cout << "=== Example 4b: per-stage ready accepts 0x03 into empty s0 while s2 is blocked ===\n";

    while (!Verilated::gotFinish() && tick_count < max_ticks) {
        top->axis_clk = !top->axis_clk;
        tick_count++;
        if (tick_count == 5) top->axis_rst = 0;

        if (top->axis_clk) {
            axis_mst.update_input();
            axis_slv.update_input();
        }
        top->eval();

        if (top->axis_clk) {
            clock_count++;

            if (!sent_first && clock_count == 5) {
                axis_mst.send(std::vector<uint8_t>{0, 1, 2}, 0);
                std::cout << "[cycle " << clock_count << "] send first 3 beats (0,1,2)\n";
                sent_first = true;
            }
            if (!sent_next && clock_count == 10) {
                axis_mst.send(std::vector<uint8_t>{3, 4, 5, 6, 7, 8, 9, 10}, 0);
                std::cout << "[cycle " << clock_count << "] queue next packet (3..10) -> valid at c11 with m_ready=0\n";
                sent_next = true;
            }

            bool sv = *(axis_in_ptr.tvalid);
            bool sr = *(axis_in_ptr.tready);
            bool mv = *(axis_out_ptr.tvalid);
            bool mr = *(axis_out_ptr.tready);

            // Per-stage ready: bit 0 = s0_ready, bit 1 = s1_ready, bit 2 = s2_ready.
            bool r0 = ((top->dbg_rdy >> 0) & 1) != 0;
            bool r1 = ((top->dbg_rdy >> 1) & 1) != 0;
            bool r2 = ((top->dbg_rdy >> 2) & 1) != 0;

            if (sv && sr) send_hs++;
            if (mv && mr) recv_hs++;

            if (!(r0 == r1 && r1 == r2 && r2 == mr)) split_cycles++;

            if (clock_count >= 3 && clock_count <= 45) {
                std::cout << "c" << std::setw(2) << clock_count
                          << " | s_v=" << (int)sv << " s_d=" << (int)*(axis_in_ptr.tdata)
                          << " || r0=" << (int)r0 << " r1=" << (int)r1
                          << " r2=" << (int)r2 << " mr=" << (int)mr
                          << " || m_v=" << (int)mv << " m_d=" << (int)*(axis_out_ptr.tdata)
                          << "\n";
            }

            if (!first_cycle) js << ",\n";
            first_cycle = false;
            js << "    {\"cycle\":" << clock_count
               << ",\"s_valid\":" << (int)sv
               << ",\"s_ready\":" << (int)sr
               << ",\"s_data\":"  << (int)*(axis_in_ptr.tdata)
               << ",\"m_valid\":" << (int)mv
               << ",\"m_ready\":" << (int)mr
               << ",\"m_data\":"  << (int)*(axis_out_ptr.tdata)
               << ",\"r1\":" << (int)r1
               << ",\"r2\":" << (int)r2
               << ",\"stages\":[";
            for (int i = 0; i < STAGE_N; i++) {
                if (i) js << ",";
                bool v = ((top->dbg_vld >> i) & 1) != 0;
                uint8_t d = static_cast<uint8_t>((top->dbg_dat >> (i * DW)) & 0xFF);
                js << "{\"v\":" << (int)v << ",\"d\":" << (int)d << "}";
            }
            js << "]}";

            if (!axis_slv.empty()) {
                std::vector<uint8_t> got;
                ssize_t n = axis_slv.recv(got);
                std::cout << "[cycle " << clock_count << "] recv size=" << n << ": ";
                for (size_t i = 0; i < got.size(); i++)
                    std::cout << std::hex << std::setw(2) << std::setfill('0')
                              << (int)got[i] << std::dec << " ";
                std::cout << "\n";
                recv_bytes = got;
            }

            axis_mst.update_output();
            axis_slv.set_tready(slv_ready_pattern((int)clock_count + 1));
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
    std::cout << "recv bytes      : " << recv_bytes.size() << "\n";
    std::cout << "split-ready cyc : " << split_cycles << "\n";
    std::cout << "recv values     :"; for (auto v : recv_bytes) std::cout << " " << (int)v; std::cout << "\n";
    std::cout << "expected state  : after c10 [empty,empty,0x02]; c11 [0x03,empty,0x02]; c12 [0x04,0x03,0x02]\n";
    std::cout << "outputs: waveform.vcd, trace.json\n";
    return 0;
}
