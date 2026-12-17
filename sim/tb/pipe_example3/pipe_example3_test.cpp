/******************************************************************************
 * Copyright (C) 2025 dozecat. All rights reserved.
 * SPDX-License-Identifier: MIT
 *
 * @file        pipe_example3_test.cpp
 * @brief       Example 3: output-gated pipeline — only the outlet decides
 * @see         https://github.com/dozecat/vaxivip
 *
 * @details     Verilator C++ TB using the vaxivip AXI4-Stream BFM.
 *              Sink is busy (m_tready=0) for cycles 6..10, then ready.
 *              Sender presents a 16-beat packet from cycle 6.
 *              While s2 is empty the pipeline still advances under busy
 *              (fill-despite-stall: 3 beats); once full it freezes for 2
 *              cycles, then finishes 16 in / 16 out.
 *              Emits waveform.vcd and trace.json (animation source).
 ******************************************************************************/

#include "Vpipe_example3_tb.h"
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

// Sink busy (m_tready=0) for cycles 6..10; ready otherwise.
// Sender presents its 16-beat packet at cycle 6, so the first three
// beats are accepted while the sink is still busy (s2 empty => pipe_en).
static bool slv_ready_pattern(int c) {
    if (c >= 6 && c <= 10) return false;
    return true;
}

static void pipe_connect(AXIS& s, AXIS& m, Vpipe_example3_tb* top) {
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

    Vpipe_example3_tb* top = new Vpipe_example3_tb;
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
    const uint64_t max_ticks = 240;   // 120 clocks
    const int PKT_LEN = 16;
    bool sent = false;                 // one full 16-beat packet at cycle 6

    int send_hs = 0, recv_hs = 0;
    int freeze_cycles = 0;        // full pipeline and ready low
    int fill_despite_stall = 0;   // not full, ready low, pipeline still advances
    std::vector<uint8_t> recv_bytes;

    std::ofstream js("trace.json");
    js << "{\n";
    js << "  \"title\": \"Example 3: output-gated, only outlet decides\",\n";
    js << "  \"stage\": " << STAGE_N << ",\n";
    js << "  \"dw\": " << DW << ",\n";
    js << "  \"cycles\": [\n";

    bool first_cycle = true;

    std::cout << "=== Example 3: output-gated (only outlet) — fill while sink busy ===\n";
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
                for (int i = 0; i < PKT_LEN; i++)
                    data[i] = static_cast<uint8_t>(i);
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
            bool    en  = (bool)top->dbg_en;

            if (sv && sr) send_hs++;
            if (mv && mr) recv_hs++;

            int occ = 0;
            for (int i = 0; i < STAGE_N; i++)
                if (((top->dbg_vld >> i) & 1) != 0) occ++;
            bool any_valid = (occ != 0);

            if (occ < STAGE_N && !mr && en) fill_despite_stall++;
            if (occ >= STAGE_N && !mr && any_valid) freeze_cycles++;

            if (clock_count >= 3 && clock_count <= 45) {
                std::cout << "c" << std::setw(2) << clock_count
                          << " | occ=" << occ << " en=" << (int)en
                          << " s_v=" << (int)sv << " s_r=" << (int)sr
                          << " s_d=" << (int)sd
                          << " || m_v=" << (int)mv << " m_r=" << (int)mr
                          << " m_d=" << (int)md << "\n";
            }

            if (!first_cycle) js << ",\n";
            first_cycle = false;
            js << "    {\"cycle\":" << clock_count
               << ",\"occ\":"     << occ
               << ",\"pipe_en\":" << (int)en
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
            axis_slv.set_tready(slv_ready_pattern((int)clock_count + 1));
            axis_slv.update_output();

            // Drain received packets after update_output().
            while (!axis_slv.empty()) {
                std::vector<uint8_t> got;
                ssize_t n = axis_slv.recv(got);
                std::cout << "[cycle " << clock_count << "] recv size=" << n << ": ";
                for (size_t i = 0; i < got.size(); i++)
                    std::cout << std::hex << std::setw(2) << std::setfill('0')
                              << (int)got[i] << std::dec << " ";
                std::cout << "\n";
                recv_bytes.insert(recv_bytes.end(), got.begin(), got.end());
            }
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
    std::cout << "send handshakes       : " << send_hs << "\n";
    std::cout << "recv handshakes       : " << recv_hs << "\n";
    std::cout << "recv bytes            : " << recv_bytes.size() << "\n";
    std::cout << "fill-despite-stall cy : " << fill_despite_stall << "\n";
    std::cout << "freeze cycles (full)  : " << freeze_cycles << "\n";
    bool ok = (recv_bytes.size() == PKT_LEN);
    for (int i = 0; ok && i < PKT_LEN; i++)
        if (recv_bytes[i] != static_cast<uint8_t>(i)) ok = false;
    std::cout << "data intact           : " << (ok ? "PASS" : "FAIL") << "\n";
    std::cout << "outputs: waveform.vcd, trace.json\n";
    return 0;
}
