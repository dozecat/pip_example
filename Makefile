# Run all Verilator testbenches: make sim | make lint | make clean

TB_DIRS := $(sort $(dir $(wildcard sim/tb/pipe_example*/Makefile)))

.PHONY: sim lint clean
sim:
	@set -e; for d in $(TB_DIRS); do \
		echo "==== $$d"; \
		$(MAKE) -C $$d sim; \
	done

lint:
	@set -e; for d in $(TB_DIRS); do \
		echo "==== $$d"; \
		$(MAKE) -C $$d lint; \
	done

clean:
	@set -e; for d in $(TB_DIRS); do $(MAKE) -s -C $$d clean; done
