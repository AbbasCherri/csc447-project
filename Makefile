CC      ?= cc
CFLAGS  ?= -Isrc/common -std=c17 -D_POSIX_C_SOURCE=200809L -O2 -ffp-contract=off -Wall -Wextra
CORE    := src/common/image.c src/common/api.c src/common/ppm_io.c
BIN     := build

all: $(BIN)/reference $(BIN)/omp_variants $(BIN)/sched_pthreads $(BIN)/gen_ppm

$(BIN):
	mkdir -p $@

$(BIN)/reference: $(CORE) src/sequential/reference.c | $(BIN)
	$(CC) $(CFLAGS) $^ -lm -o $@
$(BIN)/omp_variants: $(CORE) src/openmp/omp_variants.c | $(BIN)
	$(CC) $(CFLAGS) -fopenmp $^ -lm -o $@
$(BIN)/sched_pthreads: $(CORE) src/pthreads/sched_pthreads.c | $(BIN)
	$(CC) $(CFLAGS) -pthread $^ -lm -o $@
$(BIN)/gen_ppm: tools/gen_ppm.c | $(BIN)
	$(CC) $(CFLAGS) $^ -o $@

# make run [IMAGES=4 WIDTH=1600 HEIGHT=1200 THREADS=4 VARIANTS=12]
# Generates IMAGES synthetic inputs, runs the sequential reference, then the parallel
# version (omp_variants), and prints a side-by-side comparison.
# Use INPUTS="a.ppm b.ppm" to run on your own images instead of generated ones.
IMAGES   ?= 4
WIDTH    ?= 1600
HEIGHT   ?= 1200
THREADS  ?= $(shell nproc)
VARIANTS ?= 12
RUNDIR   ?= run_out

run: $(BIN)/reference $(BIN)/omp_variants $(BIN)/gen_ppm
	@set -e; mkdir -p $(RUNDIR)/in $(RUNDIR)/seq; \
	inputs="$(INPUTS)"; \
	if [ -z "$$inputs" ]; then \
	  for i in $$(seq 1 $(IMAGES)); do ./$(BIN)/gen_ppm $(WIDTH) $(HEIGHT) $$i $(RUNDIR)/in/img$$i.ppm; done; \
	  inputs="$$(ls $(RUNDIR)/in/img*.ppm | head -n $(IMAGES))"; \
	fi; \
	echo "== Sequential (reference) =="; \
	./$(BIN)/reference $(RUNDIR)/seq $$inputs | tee $(RUNDIR)/seq.log; \
	echo; echo "== Parallel (omp_variants, $(THREADS) threads, $(VARIANTS) variants/source) =="; \
	./$(BIN)/omp_variants $(RUNDIR) $(THREADS) $(VARIANTS) $$inputs | tee $(RUNDIR)/par.log; \
	echo; echo "== Comparison =="; \
	seq_s=$$(sed -n 's/.*full program: \([0-9.]*\) s.*/\1/p' $(RUNDIR)/seq.log); \
	par_ms=$$(sed -n 's/.*omp tasks \([0-9.]*\) ms.*/\1/p' $(RUNDIR)/par.log); \
	omp_seq_ms=$$(sed -n 's/.*| seq \([0-9.]*\) ms.*/\1/p' $(RUNDIR)/par.log); \
	awk -v s="$$seq_s" -v p="$$par_ms" -v o="$$omp_seq_ms" 'BEGIN { \
	  printf "reference (sequential)       : %9.1f ms\n", s*1000; \
	  printf "omp_variants sequential pass : %9.1f ms\n", o; \
	  printf "omp_variants parallel (tasks): %9.1f ms\n", p; \
	  printf "speedup vs omp sequential    : %9.2fx\n", o/p; \
	  printf "speedup vs reference         : %9.2fx\n", s*1000/p }'; \
	echo "(omp_variants uses a richer recipe than reference, so its own sequential pass is the like-for-like baseline)"

clean:
	rm -rf $(BIN)
