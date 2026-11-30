# Parallel versions

Build: `make` (gcc with OpenMP; `mingw32-make` on Windows). The pixel library (`src/common/image.c`,
`api.c`, `studio.h`) and `reference.c` are unchanged; both Project 4 programs reuse
`studio_image_process` through `src/common/variants.c`. `gen_ppm W H SEED OUT.ppm` makes test images.

## Project 4 - OpenMP tasks: `omp_variants OUTDIR THREADS VARIANTS in1.ppm [in2.ppm ...]`
- VARIANTS 12..60 per source. Params are a pure function of the variant index:
  width {160,320,640}, brightness {-20,0,20,40}, effect {none,gaussian,sharpen,grayscale,boxblur}.
- One `parallel num_threads(THREADS)` region, one `single` producer that loads each source and
  creates one `task` per variant (`firstprivate(src, p)`), then `taskwait`. Sources are shared
  read-only and freed only after the taskwait; each task writes only its own `Variant` record
  (output size, status, thread id) and its own output buffer. No locks.
- Runs the sequential loop and the task version alternately `REPS` times (default 5) over the same
  inputs, timed from before the first load to after the last save, and reports MEDIAN times,
  speedup = median seq / median tasks, throughput (variants/s) and tasks per thread.
- After the timer: reloads every output, hashes it and checks each task output is bit-identical to
  the sequential one; writes `OUTDIR/{seq,omp}/manifest.csv`.
- `seq_variants` is the same sequential loop as a separate program compiled without OpenMP;
  `make check` verifies its files are byte-identical to the task outputs.

## Extra: Pthreads scheduling (Project-5 style, not required for Project 4): `sched_pthreads OUTDIR P in1.ppm [in2.ppm ...]`
- Job = load, resize to SCALE% (default 50, so cost tracks image size), brightness, gaussian, sharpen, save.
- sequential / fixed (contiguous block of N/P jobs per thread) / dynamic (mutex-protected next-job
  index; job runs outside the lock). Per-worker job count, busy, queue, finish and idle times,
  imbalance = max busy / mean busy. Verifies each job ran exactly once and outputs match sequential.
- Queue overhead = time in lock/fetch/unlock (microseconds per job, negligible vs. tens/hundreds of
  ms per job). Remaining imbalance in dynamic mode comes from the last big job(s) started late
  (granularity), memory-bandwidth contention, and per-job I/O variance. Listing big images first
  (LPT-style) shrinks it; fixed blocks suffer when sizes are clustered in the input order.
