CSC447 Project 4 - Parallel Image Generation (OpenMP tasks)
=============================================================

Generates many deterministic variants of each source image (output size x brightness x
effect) with a sequential program and with an OpenMP-task program, checks that both
produce identical outputs, and measures time, speedup and throughput.


1. Files
--------
src/common/image.c, api.c, studio.h  Reused Creative Space pixel library (resize, brightness,
                                     filters). Unchanged.
src/common/ppm_io.c/.h               PPM (P6) load/save, FNV-1a hash, portable make_dir.
src/common/variants.c/.h             Variant definition shared by both versions: parameters,
                                     generate (resize->brightness->effect->save), verification,
                                     manifest, median, sequential baseline loop.
src/sequential/seq_variants.c        SEQUENTIAL program (built without OpenMP).
src/openmp/omp_variants.c            PARALLEL program (OpenMP parallel/single/task/taskwait).
                                     Also re-times the sequential loop in the same process so
                                     the speedup compares identical work under identical
                                     conditions.
src/sequential/reference.c           Instructor-supplied reference runner (unchanged).
src/pthreads/sched_pthreads.c        Extra Pthreads job-scheduling program (not part of the
                                     Project 4 requirement).
tests/check_app4.c                   Conformance test vs dataset.json "app4" expected pixels.
tools/prepare_inputs.py              Converts the Creative Space PNGs to PPM (SHA-256 checked
                                     against dataset.json; stdlib PNG decoder, no Pillow)
                                     and generates synthetic sources.
tools/demo.py                        Live-demo sequence used by "make demo".
tools/gen_ppm.c                      Deterministic synthetic PPM generator.
tools/check.py                       Runs all correctness checks.
bench/run_experiments.py             Runs all experiments, writes results/ (CSV, tables, plots).
Makefile                             Build and convenience targets.
*.png, dataset.json                  Creative Space sample images and operation examples.


2. Dependencies
---------------
- C17 compiler with OpenMP:  gcc (tested: gcc 16.2.0, MSYS2 UCRT64, Windows 11).
    Windows : MSYS2 -> pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-make
              (use "mingw32-make" from PowerShell/cmd, or "make" inside an MSYS2 shell)
    Linux/WSL: sudo apt install build-essential python3
- Python 3 (standard library only) for input preparation, checks and the demo.
  The PNG samples are decoded with Python's zlib module; Pillow is NOT needed.
- Optional: matplotlib, only to redraw the plots (pip install matplotlib). Without it
  "make bench" still writes results.csv and results.md and skips the plots.


3. One command (Linux)
----------------------
    make demo

Builds everything, prepares the inputs, runs every correctness check (section 7) and then
the live-demo sequence: the sequential program and the OpenMP program on the Creative
Space large.png, OpenMP with 2 threads and with all threads, a SHA-256 comparison of all
outputs, and the dataset.json cases. Needs only gcc, make and python3. Use
"make demo THREADS=8" to choose the thread count (default: all logical cores).


4. Build
--------
    make                     (Linux/WSL/MSYS2 shell)
    mingw32-make CC=gcc      (Windows PowerShell/cmd)

Executables go to build/. Exact compile command of the two Project 4 programs:
    gcc -Isrc/common -std=c17 -D_POSIX_C_SOURCE=200809L -O2 -ffp-contract=off -Wall -Wextra \
        src/common/image.c src/common/api.c src/common/ppm_io.c src/common/variants.c \
        src/sequential/seq_variants.c -lm -o build/seq_variants
    gcc -Isrc/common -std=c17 -D_POSIX_C_SOURCE=200809L -O2 -ffp-contract=off -Wall -Wextra \
        -fopenmp \
        src/common/image.c src/common/api.c src/common/ppm_io.c src/common/variants.c \
        src/openmp/omp_variants.c -lm -o build/omp_variants

(On Windows, replace "make" with "mingw32-make" in every command below and the programs
are build\seq_variants.exe etc.)


5. Input preparation
--------------------
    make inputs              (= python tools/prepare_inputs.py)

Creates inputs/:
- constant, impulse, thin-horizontal, thin-vertical, odd-gradient, small, large, checker
  (.ppm) - the Creative Space samples, converted from the PNGs after checking each file's
  SHA-256 and size against dataset.json.
- synth-WxH-1.ppm, synth-WxH-2.ppm for 640x480, 1280x720, 1920x1080, 2560x1440, 3840x2160.
Any other image must first be converted to binary RGB PPM (P6), e.g. with
ImageMagick "convert in.jpg in.ppm" or, if Pillow is installed,
    python3 -c "from PIL import Image; Image.open('in.jpg').convert('RGB').save('in.ppm')"


6. Running
----------
    build/seq_variants OUTDIR VARIANTS in1.ppm [in2.ppm ...]
    build/omp_variants OUTDIR THREADS VARIANTS in1.ppm [in2.ppm ...]

    THREADS  : OpenMP team size (num_threads clause), e.g. 1, 2, 4, 6, 12.
    VARIANTS : variants per source, 1..60 (assignment uses >= 12).
    REPS     : environment variable, repetitions per mode (default 5); medians are reported.

Example (12 variants of two 1080p images with 6 threads):
    build/omp_variants run_out 6 12 inputs/synth-1920x1080-1.ppm inputs/synth-1920x1080-2.ppm
or  make run THREADS=6 VARIANTS=12

Outputs: OUTDIR/seq/out-SSS-VVV.ppm and OUTDIR/omp/out-SSS-VVV.ppm (SSS = source number,
VVV = variant number) and OUTDIR/{seq,omp}/manifest.csv listing, for every output, its
file name, source, variant, size, brightness, effect, the OpenMP thread that ran it and the
FNV-1a hash of the saved file.

Variant v of every source (pure function of v, so runs are deterministic):
    width      = {160, 320, 640}[v % 3]   (aspect ratio preserved, bilinear)
    brightness = {-20, 0, +20, +40}[v % 4]
    effect     = {none, gaussian, sharpen, grayscale, box blur}[v % 5]
3, 4 and 5 are pairwise coprime, so all 60 possible variants are distinct.


7. Reproducing one correctness test
-----------------------------------
    make check               (= python tools/check.py)

Runs, and prints PASS/FAIL for:
 a) check_app4: the 12 Project 4 operation examples from dataset.json (constant image,
    widths 160/320/640 x brightness -20/-10/0/+10); EVERY output pixel must equal the
    expected value.
 b) omp_variants on all 8 Creative Space samples (incl. 1x17, 17x1 and 257x129 edge cases),
    12 variants each, with 1, 3 and all threads: after timing, every saved file is reloaded
    and hashed; each task output must be bit-identical to the sequential output.
 c) seq_variants (separate sequential program) vs omp_variants: all 96 files byte-identical.

A single manual test:
    build/omp_variants run_out/t 4 12 inputs/large.ppm
    -> last line of the report: "check: all outputs identical to sequential"


8. Reproducing the main experiments
-----------------------------------
    make bench               (= python bench/run_experiments.py, about 5 minutes)
    python bench/run_experiments.py --quick       (smoke test, about 30 s)

Writes results/results.csv, results/results.md (system info + tables) and the plots
results/time_vs_threads.png, speedup_vs_threads.png, speedup_vs_variants.png and
throughput_vs_resolution.png. Configurations (median of 7 repetitions each):
  A threads    : 2 x 1920x1080 sources, 24 variants each, threads 1,2,4,6,8,10,12
  B variants   : 2 x 1920x1080, 12/24/36/48/60 variants each, all threads
  C resolution : 2 sources each of 640x480, 1024x768 (Creative Space large.png used twice),
                 1280x720, 1920x1080, 2560x1440, 3840x2160; 12 variants each, all threads
  D samples    : the 8 Creative Space samples, 12 variants each, all threads


9. Timing method
----------------
Wall-clock time (QueryPerformanceCounter on Windows, CLOCK_MONOTONIC elsewhere).
Both versions start the timer before the first source image is loaded and stop it after
the last variant has been saved; for OpenMP this includes creating the thread team, task
creation and the taskwait. Excluded from both versions: creating output directories,
allocating the result table and computing variant parameters/filenames (one-time setup),
and, after the timer, the correctness check (reload + hash), manifest writing and printing.
Speedup = median sequential time / median OpenMP time. Throughput = output variants /
elapsed seconds.
