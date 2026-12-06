# Host-side simulation of main.c (see sim.c). Needs a host gcc, e.g.:
#   nix shell nixpkgs#gcc --command make -C firmware/test          (scenarios)
#   nix shell nixpkgs#gcc --command make -C firmware/test all      (scenarios, wrap, fuzz, sanitizers)
#   make fuzz SEEDS=500 FUZZ_S=3600                                 (longer random run)
#   nix shell nixpkgs#gcc.cc --command make cov                     (gcov needs gcc.cc)
CC ?= gcc
CFLAGS = -O1 -g -std=gnu11 -Wall -Wextra -Wno-unused-function -I fake
SEEDS ?= 50
FUZZ_S ?= 1800
SCEN = $$(./sim list | awk '{print $$1}' | grep -v '^fuzz$$')

run: sim
	@fail=0; for s in $(SCEN); do ./sim $$s | grep -v 'info t=' || fail=1; done; exit $$fail

all: run wrap fuzz san

sim: sim.c ../main.c ../config.h $(wildcard fake/*/*.h)
	$(CC) $(CFLAGS) -o $@ sim.c -lm

# Same scenarios with the firmware ms counter wrapping (49.7 days) during boot / after boot.
wrap: sim
	@fail=0; for w in 3000 9500; do for s in $(SCEN); do \
	  SIM_WRAP=$$w ./sim $$s >/dev/null || { echo "FAIL wrap=$$w $$s"; fail=1; }; done; done; \
	echo "wrap: done"; exit $$fail

# Random inputs and faults with invariant and liveness checks, SEEDS x FUZZ_S seconds.
fuzz: sim
	@fail=0; for n in $$(seq 1 $(SEEDS)); do \
	  SIM_SEED=$$n SIM_FUZZ_S=$(FUZZ_S) ./sim fuzz > fuzz_$$n.log || { echo "FAIL seed $$n (fuzz_$$n.log)"; fail=1; continue; }; \
	  rm -f fuzz_$$n.log; done; echo "fuzz: $(SEEDS) seeds x $(FUZZ_S) s done"; exit $$fail

# AddressSanitizer + UBSan build: scenarios + 5 fuzz seeds.
san: sim.c ../main.c ../config.h
	$(CC) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=all -o sim_san sim.c -lm
	@fail=0; for s in $(SCEN); do ./sim_san $$s >/dev/null 2>san.log || { echo "SAN FAIL $$s"; cat san.log; fail=1; }; done; \
	for n in 1 2 3 4 5; do SIM_SEED=$$n SIM_FUZZ_S=$(FUZZ_S) ./sim_san fuzz >/dev/null 2>san.log || { echo "SAN FAIL fuzz $$n"; cat san.log; fail=1; }; done; \
	rm -f san.log; echo "san: done"; exit $$fail

# Line/branch coverage of main.c over all scenarios + 5 fuzz seeds -> main.c.gcov
cov: sim.c ../main.c ../config.h
	rm -f *.gcda
	$(CC) -O0 --coverage -std=gnu11 -I fake -o sim_cov sim.c -lm
	@for s in $$(./sim_cov list | awk '{print $$1}' | grep -v '^fuzz$$'); do ./sim_cov $$s >/dev/null || true; done; \
	for n in 1 2 3 4 5; do SIM_SEED=$$n SIM_FUZZ_S=$(FUZZ_S) ./sim_cov fuzz >/dev/null || true; done
	gcov -b -o sim_cov-sim sim.c | grep -A4 "main.c'"
	@echo "never executed:"; grep -E '^ +#####:' main.c.gcov | sed 's/^ *#####: *//'

clean:
	rm -f sim sim_san sim_cov *.gcda *.gcno *.gcov *.csv *.log

.PHONY: run all wrap fuzz san cov clean
