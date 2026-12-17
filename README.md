# pip_example

三级流水线的 **valid/ready 握手与反压** Verilog 示例。

- RTL 和 testbench wrapper 全部使用 **Verilog-2005**（`.v`，不使用 SystemVerilog 语法）
- 仿真：Verilator + C++ testbench；AXI4-Stream BFM 头文件在 `sim/bfm/`
- 8 个 testbench 对应从「无反压」到「逐级反压」的 8 个小例子
- C++ 每个文件约 60–75 行：只保留激励、握手采样、最后一行检查结果

## 例子

| 目录 | 行为 / 看点 |
|---|---|
| `pipe_example1` | 无反压，valid-only 3 级流水线：16 进 16 出 |
| `pipe_example0` | 同 example1，但接收端忙 3 拍：16 发 13 收，丢 `0x05 0x06 0x07` |
| `pipe_example2` | ready 直连：`s_tready = m_tready`，下游一停整条线一起停，气泡留在管里 |
| `pipe_example2a` | 只把 ready 接给发送端：内部寄存器照常移位，16 发 8 收，数据会丢（预期） |
| `pipe_example3` | 出口放行：`pipe_en = ~s2_valid \| m_tready`；只数 s2 空不空，s2 空时下游忙也能继续灌 |
| `pipe_example3b` | 出口放行的局限：s2 有数、s0/s1 空着、`m_ready=0` → `pipe_en=0`，空位用不上 |
| `pipe_example4` | 逐级反压：每一级都有自己的 ready（`~valid \| 下一级 ready`），中间气泡可被吸收 |
| `pipe_example4b` | 同一 DUT：s2 堵住时，只要 s1/s0 空着，`0x03` 仍能逐级进入，填掉气泡 |

每级 testbench 目录下都有：

- `pipe_exampleN_tb.v`：把最小 DUT 包成带 sideband 的 AXI4-Stream 接口（Verilog-2005 wrapper）
- `pipe_exampleN_test.cpp`：C++ 激励和最终检查，输出 `waveform.vcd`
- `Makefile`

> `pipe_example2a` 返回 `PASS` 表示「按预期丢了数据」，不是测试失败。这个例子用来看：只把 ready 接给发送端还不够。

## C++ testbench 的写法

每个 testbench 只做四件事：

1. 用 `connect_source()` 把 DUT 的 s-side 接到 `axis_master`
2. 每个上升沿用 `valid && ready` 数一次握手；`m_tready` 直接按 pattern 驱动
3. 跑固定拍数（不打印逐拍 log）
4. 最后 `printf` 一行 `sent / recv / PASS`，并打开 `waveform.vcd`

调用顺序参考 `vaxivip` 的 `tb/axis/axis_test.cpp`：上升沿前 `update_input()`，`top.eval()` 之后 `update_output()`。
为了简单，这 8 个例子不接 `axis_slave` BFM：下游 `m_tready` 需要按拍变化，直接赋值最直观。
`src.log.quiet = true` 关掉 BFM 的逐包 hexdump；检查只保留最后的 `received == packet`。
原先用于视频动画的逐拍 `trace.json` 写入已经移除，本仓库不再生成它。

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

每次 `make sim` 会在该 example 目录生成 `waveform.vcd`；该文件已写进 `.gitignore`。

## 从 SystemVerilog 迁移到 Verilog-2005 的改动

- `.sv` → `.v`；`logic` → 连续赋值用 `wire`，时序赋值用 `reg`
- `always_ff @(...)` → `always @(...)`
- testbench 的调试口 `output logic [2:0][7:0] dbg_dat` 是 SystemVerilog 的二维 packed 数组；改成等价的 24-bit 扁平 `output wire [23:0] dbg_dat`：
  - `dbg_dat[23:16]` = `s2_data`，`dbg_dat[15:8]` = `s1_data`，`dbg_dat[7:0]` = `s0_data`
- 每个 Makefile 显式加 `--language 1364-2005`，避免 Verilator 对 `.v` 的默认版本产生歧义
- 迁移后 Verilator lint 和 8 个 `make sim` 全部通过

## 目录

```
.
├── rtl/
│   └── pipe_example{0,1,2,2a,3,4}.v
├── sim/
│   ├── bfm/
│   │   ├── axis/         # axis_master / axis_slave / axis_ptr + axis_connect.hpp
│   │   └── log.hpp, sig.hpp
│   └── tb/
│       └── pipe_example*/
└── Makefile              # 一次跑完 8 个例子
```
