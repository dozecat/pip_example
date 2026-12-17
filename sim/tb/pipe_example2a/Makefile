# Run one example: make -C sim/tb/pipe_example2a sim
# Outputs: waveform.vcd, trace.json (written to this directory)

# Module configuration
MODULE   = pipe_example2a_tb
DUT      = pipe_example2a
TOP      = ./$(MODULE).v
TEST_CPP = ./pipe_example2a_test.cpp

# Shared sources (RTL + BFM headers), relative to this directory
RTL_DIR  = ../../../rtl
BFM_DIR  = ../../bfm
DUT_V   = $(RTL_DIR)/$(DUT).v
BFM_DIRS = $(abspath $(BFM_DIR)) $(abspath $(BFM_DIR)/axis)
CPP_INC_FLAGS = $(foreach dir, $(BFM_DIRS), -I$(dir))

# Verilator executable (set path here if not in system PATH)
VERILATOR = verilator
VFLAGS    = --language 1364-2005 -Wall --trace --no-trace-params --x-assign unique --x-initial unique \
            -Wno-PINCONNECTEMPTY -Wno-NULLPORT -Wno-PROCASSINIT -Wno-GENUNNAMED \
            -Wno-IMPLICIT -Wno-PINNOTFOUND -Wno-PINMISSING -Wno-WIDTHEXPAND \
            -Wno-WIDTHTRUNC -Wno-UNUSEDPARAM -Wno-SYNCASYNCNET

# Run simulation (default target)
.PHONY: sim
sim: waveform.vcd

# Generate Verilator project files only (no build)
.PHONY: verilate
verilate: .stamp.verilate

# Generate Verilator project files and build the simulation executable
.PHONY: build
build: .stamp.verilate ./obj_dir/V$(MODULE)

# Open the waveform (GTKWave by default, or WAVE_VIEWER=surfer make waves)
WAVE_VIEWER ?= gtkwave

.PHONY: waves
waves: waveform.vcd
	@echo
	@echo "### WAVES ###"
	$(WAVE_VIEWER) waveform.vcd

# Run the simulation to produce the VCD waveform
waveform.vcd: ./obj_dir/V$(MODULE)
	@echo
	@echo "### SIMULATING ###"
	@./obj_dir/V$(MODULE)

# Build the simulation executable using the generated makefile
./obj_dir/V$(MODULE): .stamp.verilate
	@echo
	@echo "### BUILDING SIM ###"
	$(MAKE) -C obj_dir -f V$(MODULE).mk V$(MODULE)

# Force regeneration on every run
FORCE:

# Run Verilator to generate project files
.stamp.verilate: $(TOP) $(TEST_CPP) $(DUT_V) $(wildcard $(BFM_DIR)/*.hpp) $(wildcard $(BFM_DIR)/axis/*.hpp) FORCE
	@echo
	@echo "### VERILATING ###"
	$(VERILATOR) $(VFLAGS) -cc $(TOP) $(DUT_V) --top-module $(MODULE) --exe $(TEST_CPP) \
		-CFLAGS "$(CPP_INC_FLAGS)" -y $(RTL_DIR) -public
	@touch .stamp.verilate

# Lint Verilog-2005 code using Verilator
.PHONY: lint
lint: $(TOP) $(DUT_V)
	$(VERILATOR) --lint-only --language 1364-2005 $(TOP) $(DUT_V) --top-module $(MODULE) -y $(RTL_DIR)

# Clean all generated files and directories
.PHONY: clean
clean:
	rm -rf .stamp.verilate ./obj_dir waveform.vcd
