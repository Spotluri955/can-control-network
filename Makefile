# Host-side targets. The firmware itself builds in STM32CubeIDE (see README).
test:
	$(MAKE) -C tests clean all

sim:
	$(MAKE) -C sim
	./sim/can_sim sim/RESULTS.md

clean:
	$(MAKE) -C tests clean
	$(MAKE) -C sim clean

.PHONY: test sim clean
