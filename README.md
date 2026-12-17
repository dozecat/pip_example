# pip_example

三级流水线的 valid/ready 握手与反压示例（Verilog-2005）。

## 怎么跑

需要 Verilator 5.x 和 g++。进入任意一个 testbench 目录后 `make`：

```sh
cd sim/tb/pipe_example1
make
```

运行后会打印结果，并生成 `waveform.vcd`。`make lint` 只做静态检查，`make clean` 清除生成文件。

## 各个仿真

| 目录 | 内容 |
|---|---|
| `sim/tb/pipe_example1` | 无反压：16 进 16 出 |
| `sim/tb/pipe_example0` | 无反压但接收端忙 3 拍：16 发 13 收，丢 `0x05`–`0x07` |
| `sim/tb/pipe_example2` | ready 直连：下游一停，整条流水线一起停 |
| `sim/tb/pipe_example2a` | 只把 ready 接给发送端：内部仍在移位，16 发 8 收 |
| `sim/tb/pipe_example3` | 出口放行：s2 空着时，下游忙也能继续收 |
| `sim/tb/pipe_example3b` | 出口放行的局限：s2 有数，s0/s1 空着也用不上 |
| `sim/tb/pipe_example4` | 逐级反压：每一级都有自己的 ready，可以吸收气泡 |
| `sim/tb/pipe_example4b` | 逐级反压：s2 堵住时，`0x03`、`0x04` 仍能填进 s0/s1 |
