/******************************************************************************
 * Copyright (C) 2025 dozecat. All rights reserved.
 * SPDX-License-Identifier: MIT
 *
 * @file        pipe_example4_test.cpp
 * @brief       Example 4: 3-stage pipeline with per-stage valid/ready handshake
 * @see         https://github.com/dozecat/vaxivip
 *
 * @details     Verilator C++ TB using the vaxivip AXI4-Stream BFM.
 *              Top level is the HDL wrapper `pipe_example4_tb`, which packs
 *              `pipe_example4` into a full AXI4-Stream interface.
 *              The sink uses the same ready pattern as Example 2 so the two
 *              can be compared cycle by cycle.
 *              Emits waveform.vcd and trace.json (animation source).
 ******************************************************************************/

#include "Vpipe_example4_tb.h"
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

// Same sink ready pattern as Example 2.
static bool slv_ready_pattern(int c) {
    if (c < 8) return true;
    return ((c - 8) % 8) < 5;
}

static void pipe_connect(AXIS& s, AXIS& m, Vpipe_example4_tb* top) {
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

    Vpipe_example4_tb* top = new Vpipe_example4_tb;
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
    const int PKT_LEN = 16;
    bool sent = false;

    int send_hs = 0, recv_hs = 0;
    int split_cycles = 0;        // cycles where the 4 ready signals differ
    std::vector<uint8_t> recv_bytes;

    std::ofstream js("trace.json");
    js << "{\n";
    js << "  \"title\": \"Example 4: per-stage backpressure\",\n";
    js << "  \"stage\": " << STAGE_N << ",\n";
    js << "  \"dw\": " << DW << ",\n";
    js << "  \"cycles\": [\n";

    bool first_cycle = true;

    std::cout << "=== Example 4: per-stage handshake pipeline, periodic backpressure ===\n";
    std::cout << "STAGE=3, payload=0.." << PKT_LEN - 1 << "\n\n";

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
    bool ok = (recv_bytes.size() == PKT_LEN);
    for (int i = 0; ok && i < PKT_LEN; i++)
        if (recv_bytes[i] != static_cast<uint8_t>(i)) ok = false;
    std::cout << "data intact     : " << (ok ? "PASS" : "FAIL") << "\n";
    std::cout << "outputs: waveform.vcd, trace.json\n";
    return 0;
}
