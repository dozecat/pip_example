# pip_example

三级流水线的 **valid/ready 握手与反压** Verilog 示例。

- RTL 和 testbench wrapper 全部使用 **Verilog-2005**（`.v`，不使用 SystemVerilog 语法）
- 仿真：Verilator + C++ testbench；AXI4-Stream BFM 头文件在 `sim/bfm/`
- 8 个 testbench 对应从「无反压」到「逐级反压」的 8 个小例子

## 例子

| 目录 | 行为 / 看点 |
|---|---|
| `pipe_example1` | 无反压，valid-only 3 级流水线：16 进 16 出 |
| `pipe_example0` | 同 example1，但接收端 cycle 13–15 忙 3 拍：16 发 13 收，丢 `0x05 0x06 0x07` |
| `pipe_example2` | ready 直连：`s_tready = m_tready`，下游一停整条线一起停，气泡留在管里 |
| `pipe_example2a` | 只把 ready 接给发送端：内部寄存器照常移位，数据会丢（`data intact: FAIL` 是预期结果） |
| `pipe_example3` | 出口放行：`pipe_en = ~s2_valid \| m_tready`；只数 s2 空不空，s2 空时下游忙也能继续灌 |
| `pipe_example3b` | 出口放行的局限：s2 有数、s0/s1 空着、`m_ready=0` → `pipe_en=0`，空位用不上 |
| `pipe_example4` | 逐级反压：每一级都有自己的 ready（`~valid \| 下一级 ready`），中间气泡可被吸收 |
| `pipe_example4b` | 同一 DUT：s2 堵住时，只要 s1/s0 空着，`0x03` 仍能逐级进入，填掉气泡 |

每级 testbench 目录下都有：

- `pipe_exampleN_tb.v`：把最小 DUT 包成带 sideband 的 AXI4-Stream 接口（Verilog-2005 wrapper）
- `pipe_exampleN_test.cpp`：C++ 激励、检查与 `trace.json` / `waveform.vcd` 输出
- `trace.json`：参考仿真结果（逐拍状态，和视频动画所用的一致）
- `Makefile`

> `pipe_example2a` 的 `data intact: FAIL` 是刻意留下的失败案例，用来说明「只把 ready 接给发送端还不够」；其余比较例子可看 `data intact: PASS` 或打印出来的状态。

## 运行

依赖：Verilator 5.x、g++、make。8 个例子都通过 `--language 1364-2005` 编译。

```sh
# 在仓库根目录：顺序跑完全部 8 个例子
make sim

# 也可以单独跑一个
make -C sim/tb/pipe_example0 lint
make -C sim/tb/pipe_example0 sim
make -C sim/tb/pipe_example0 clean
```

每次 `make sim` 会在该 example 目录生成 `waveform.vcd` 和新的 `trace.json`；这些路径已写进 `.gitignore`（`trace.json` 的参考快照仍保留，重跑结果应与它一致）。

单跑时：

```sh
make -C sim/tb/pipe_example0 lint
make -C sim/tb/pipe_example0 sim
```

## 从 SystemVerilog 迁移到 Verilog-2005 的改动

- `.sv` → `.v`；`logic` → 连续赋值用 `wire`，时序赋值用 `reg`
- `always_ff @(...)` → `always @(...)`
- testbench 的调试口 `output logic [2:0][7:0] dbg_dat` 是 SystemVerilog 的二维 packed 数组；改成等价的 24-bit 扁平 `output wire [23:0] dbg_dat`：
  - `dbg_dat[23:16]` = `s2_data`，`dbg_dat[15:8]` = `s1_data`，`dbg_dat[7:0]` = `s0_data`
  - C++ testbench 里原来的 `(dbg_dat >> (i*8)) & 0xFF` 读取方式不变
- 每个 Makefile 显式加 `--language 1364-2005`，避免 Verilator 对 `.v` 的默认版本产生歧义
- 迁移后 8 个 `trace.json` 与迁移前逐字节一致，Verilator lint 和 `make sim` 全部通过

## 目录

```
.
├── rtl/
│   └── pipe_example{0,1,2,2a,3,4}.v
├── sim/
│   ├── bfm/              # C++ AXI4-Stream BFM 头文件
│   └── tb/
│       └── pipe_example*/
└── Makefile              # 一次跑完 8 个例子
```
