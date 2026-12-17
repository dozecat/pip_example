# cd sim/tb/pipe_example2a && make
VERILATOR ?= verilator
TB = pipe_example2a_tb
DUT = ../../../rtl/pipe_example2a.v
SRC = pipe_example2a_test.cpp
BFM = $(abspath ../../bfm)

VFLAGS = --language 1364-2005 --trace --no-trace-params --x-assign unique --x-initial unique -Wno-fatal

.PHONY: all sim lint clean
all: sim

sim:
	$(VERILATOR) $(VFLAGS) --cc $(TB).v $(DUT) --top-module $(TB) \
		--exe $(SRC) -CFLAGS "-I$(BFM) -I$(BFM)/axis" -y ../../../rtl -public --build -j 4
	./obj_dir/V$(TB)

lint:
	$(VERILATOR) --lint-only --language 1364-2005 $(TB).v $(DUT) --top-module $(TB) -y ../../../rtl

clean:
	rm -rf obj_dir waveform.vcd
