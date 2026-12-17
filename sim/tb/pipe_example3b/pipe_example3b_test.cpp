/******************************************************************************
 * Copyright (C) 2025 dozecat. All rights reserved.
 * SPDX-License-Identifier: MIT
 *
 * @file        pipe_example3b_test.cpp
 * @brief       Example 3b: output-gated — s2 has data while s0/s1 are empty
 * @details     Same pipe_example3 DUT as Example 3. Verilator C++ TB:
 *              - cycle 6: send first 3-beat packet (0,1,2) with m_ready=1
 *              - cycle 9,10: s_valid=0, m_ready=1 → pipeline drains two beats
 *              - state after cycle 10: [s0=empty, s1=empty, s2=0x02], sent 03, recv 02
 *              - cycle 11 onward: m_ready=0 and a new 4-beat packet (3..6) waits at s_valid
 *              - pipe_en = (~s2_valid)||m_ready = 0 → stuck; s0's free slot is unusable
 *              Emits waveform.vcd and trace.json (animation source).
 ******************************************************************************/

#include "Vpipe_example3b_tb.h"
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
// Filling 3 beats (c6-8), draining 2 (c9,c10) leaves s2=0x02, s0=s1=empty;
// from c11 the new packet waits at s_valid with m_ready=0 → pipe_en=0.
static bool slv_ready_pattern(int c) {
    return c <= 10;
}

static void pipe_connect(AXIS& s, AXIS& m, Vpipe_example3b_tb* top) {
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

    Vpipe_example3b_tb* top = new Vpipe_example3b_tb;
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
    const int FIRST_LEN = 3;           // packet 0,1,2 at cycle 6
    const int WAIT_LEN = 4;            // packet 3..6, tries from cycle 11
    bool sent_first = false, sent_wait = false;

    int send_hs = 0, recv_hs = 0;
    int freeze_cycles = 0;        // full pipeline and ready low
    int fill_despite_stall = 0;   // not full, ready low, pipeline still advances
    std::vector<uint8_t> recv_bytes;

    std::ofstream js("trace.json");
    js << "{\n";
    js << "  \"title\": \"Example 3b: output-gated stalled with s2-only bubble\",\n";
    js << "  \"stage\": " << STAGE_N << ",\n";
    js << "  \"dw\": " << DW << ",\n";
    js << "  \"cycles\": [\n";

    bool first_cycle = true;

    std::cout << "=== Example 3b: s2-only bubble, upstream waits, m_ready=0 ===\n";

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
            if (!sent_wait && clock_count == 10) {
                axis_mst.send(std::vector<uint8_t>{3, 4, 5, 6}, 0);
                std::cout << "[cycle " << clock_count << "] queue next packet (3..6) -> s_valid waits from c11\n";
                sent_wait = true;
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
    std::cout << "recv values           :"; for (auto v : recv_bytes) std::cout << " " << (int)v; std::cout << "\n";
    std::cout << "expected state        : s0=empty s1=empty s2=0x02, sent 03, recv 02\n";
    std::cout << "outputs: waveform.vcd, trace.json\n";
    return 0;
}
