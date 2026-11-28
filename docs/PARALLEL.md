# Parallel versions

Build: `make` (needs gcc/clang with OpenMP). The sequential files (`src/common/image.c`, `api.c`,
`studio.h`, `reference.c`) are unchanged; both programs reuse `studio_image_process`.
`ppm_io.c` is the reference's PPM load/save plus a checksum. `gen_ppm W H SEED OUT.ppm` makes test images.

## Project 4 - OpenMP tasks: `omp_variants OUTDIR THREADS VARIANTS in1.ppm [in2.ppm ...]`
- VARIANTS 12..60 per source. Params are a pure function of the variant index:
  width {160,320,640}, brightness {-20,0,20,40}, effect {none,gaussian,sharpen,grayscale,boxblur}.
- One `parallel` region, one `single` producer that loads each source and creates one `task`
  per variant (`firstprivate(src, p)`), then `taskwait`. Sources are shared read-only; each task
  writes only its own `Variant` record (params, filename, hash, status) and its own output buffer.
- Runs sequential and task versions over the same inputs (load-to-save timing), checks every output
  is bit-identical, writes `OUTDIR/omp/manifest.csv`. `REPS=n` for best-of-n.

## Project 5 - Pthreads scheduling: `sched_pthreads OUTDIR P in1.ppm [in2.ppm ...]`
- Job = load, resize to SCALE% (default 50, so cost tracks image size), brightness, gaussian, sharpen, save.
- sequential / fixed (contiguous block of N/P jobs per thread) / dynamic (mutex-protected next-job
  index; job runs outside the lock). Per-worker job count, busy, queue, finish and idle times,
  imbalance = max busy / mean busy. Verifies each job ran exactly once and outputs match sequential.
- Queue overhead = time in lock/fetch/unlock (microseconds per job, negligible vs. tens/hundreds of
  ms per job). Remaining imbalance in dynamic mode comes from the last big job(s) started late
  (granularity), memory-bandwidth contention, and per-job I/O variance. Listing big images first
  (LPT-style) shrinks it; fixed blocks suffer when sizes are clustered in the input order.
