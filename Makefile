CC      ?= cc
CFLAGS  ?= -Isrc/common -std=c17 -D_POSIX_C_SOURCE=200809L -O2 -ffp-contract=off -Wall -Wextra
CORE    := src/common/image.c src/common/api.c src/common/ppm_io.c
VARCORE := $(CORE) src/common/variants.c
HDRS    := $(wildcard src/common/*.h)
BIN     := build

# Native Windows (MSYS2/MinGW gcc) produces .exe files; Linux/WSL does not.
ifeq ($(OS),Windows_NT)
EXE     := .exe
PYTHON  ?= python
THREADS ?= $(NUMBER_OF_PROCESSORS)
else
EXE     :=
PYTHON  ?= python3
THREADS ?= $(shell nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4)
endif

PROGS := reference seq_variants omp_variants sched_pthreads gen_ppm check_app4
all: $(addprefix $(BIN)/,$(addsuffix $(EXE),$(PROGS)))

$(BIN):
	$(PYTHON) -c "import os; os.makedirs('$(BIN)', exist_ok=True)"

# Instructor-supplied sequential reference runner (unchanged).
$(BIN)/reference$(EXE): $(CORE) src/sequential/reference.c $(HDRS) | $(BIN)
	$(CC) $(CFLAGS) $(filter %.c,$^) -lm -o $@
# Project 4 sequential baseline: no OpenMP flag at all.
$(BIN)/seq_variants$(EXE): $(VARCORE) src/sequential/seq_variants.c $(HDRS) | $(BIN)
	$(CC) $(CFLAGS) $(filter %.c,$^) -lm -o $@
# Project 4 parallel version: OpenMP tasks.
$(BIN)/omp_variants$(EXE): $(VARCORE) src/openmp/omp_variants.c $(HDRS) | $(BIN)
	$(CC) $(CFLAGS) -fopenmp $(filter %.c,$^) -lm -o $@
# Extra (Project-5-style) Pthreads scheduler, kept as is.
$(BIN)/sched_pthreads$(EXE): $(CORE) src/pthreads/sched_pthreads.c $(HDRS) | $(BIN)
	$(CC) $(CFLAGS) -pthread $(filter %.c,$^) -lm -o $@
$(BIN)/gen_ppm$(EXE): tools/gen_ppm.c | $(BIN)
	$(CC) $(CFLAGS) $^ -o $@
$(BIN)/check_app4$(EXE): $(CORE) tests/check_app4.c $(HDRS) | $(BIN)
	$(CC) $(CFLAGS) $(filter %.c,$^) -lm -o $@

VARIANTS ?= 12
RUNDIR   ?= run_out
INPUTS   ?= inputs/synth-1920x1080-1.ppm inputs/synth-1920x1080-2.ppm

# Convert the Creative Space PNGs (checked against dataset.json) and generate synthetic sources.
inputs: $(BIN)/gen_ppm$(EXE)
	$(PYTHON) tools/prepare_inputs.py

# Correctness checks (dataset.json app4 pixels; omp == sequential on every sample image with
# several thread counts; standalone seq_variants files byte-identical to omp_variants files).
check: all
	$(PYTHON) tools/check.py --threads $(THREADS) --variants $(VARIANTS)

# make run [THREADS=8 VARIANTS=24 INPUTS="a.ppm b.ppm"]: the standalone sequential program,
# then the OpenMP task program (which re-times its own sequential pass for the speedup).
run: all
	$(BIN)/seq_variants$(EXE) $(RUNDIR)/seq_only $(VARIANTS) $(INPUTS)
	$(BIN)/omp_variants$(EXE) $(RUNDIR) $(THREADS) $(VARIANTS) $(INPUTS)

# ONE command for demo day: build everything, prepare the inputs (no Pillow needed), run every
# correctness check, then the live-demo sequence (sequential vs OpenMP on large.png with 2 and
# THREADS threads, output hashes, dataset.json cases). Needs only gcc, make and python3.
demo: all
	$(PYTHON) tools/prepare_inputs.py
	$(PYTHON) tools/check.py --threads $(THREADS) --variants $(VARIANTS)
	$(PYTHON) tools/demo.py --threads $(THREADS)

# Full experiments -> results/results.csv, results/*.png, results/results.md
bench: all
	$(PYTHON) bench/run_experiments.py

clean:
	$(PYTHON) -c "import shutil; [shutil.rmtree(d, True) for d in ('$(BIN)', '$(RUNDIR)')]"

.PHONY: all inputs check run demo bench clean
