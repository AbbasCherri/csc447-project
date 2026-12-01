# CSC447 Project: Parallel Image Generation

A sequential C17 reference image pipeline, plus OpenMP and Pthreads parallel versions.
Students implement their own parallel versions; no completed CUDA/MPI implementation is supplied.

## Layout

```
src/
  common/       Shared pixel algorithms and I/O
    image.c       Serial pixel algorithms (read `studio_image_process` first,
                  then `resize_rgb` and `filter_rgb`)
    api.c         Buffer interface
    studio.h      Public header
    ppm_io.[ch]   PPM load/save, checksum, portable make_dir
    variants.[ch] Project 4 variant definition shared by both versions
  sequential/   seq_variants.c     Project 4 sequential program (no OpenMP)
                reference.c        Instructor reference runner (unchanged)
  openmp/       omp_variants.c     Project 4: OpenMP tasks
  pthreads/     sched_pthreads.c   Extra: Pthreads job scheduling
tests/          check_app4.c       dataset.json app4 conformance test
tools/          gen_ppm.c, prepare_inputs.py, check.py
bench/          run_experiments.py Experiments -> results/
results/        results.csv, results.md, plots
README.txt      Submission README (dependencies, exact commands, reproduction)
```

Build outputs go to `build/`, inputs to `inputs/`, run outputs to `run_out/` (all git-ignored).

## Quick start

Needs gcc with OpenMP, make and Python 3 (standard library only; matplotlib is optional and
only redraws plots). On Windows use `mingw32-make` (MSYS2 UCRT64 gcc) instead of `make`.

```sh
make demo       # ONE command: build, inputs, all checks, live-demo sequence
make            # build everything into build/
make inputs     # convert Creative Space PNGs + generate synthetic sources into inputs/
make check      # correctness: dataset.json app4 pixels, omp == sequential, seq files == omp files
make run THREADS=6 VARIANTS=12
make bench      # full experiments -> results/
```

Programs:

```sh
build/seq_variants OUTDIR VARIANTS in1.ppm [in2.ppm ...]
build/omp_variants OUTDIR THREADS VARIANTS in1.ppm [in2.ppm ...]   # REPS=n env, medians
```

See [README.txt](README.txt) for full details and [docs/PARALLEL.md](docs/PARALLEL.md) for the
parallel design.

## Algorithm conventions

- Images are packed RGB bytes, values 0-255.
- Pipeline order: resize → color (brightness, -255 to 255) → ordered filters.
- Edges are clamped; rounding is nearest-integer.
- Filters: `1` Gaussian, `2` sharpen, `3` grayscale, `4` box blur (denoise), `5` edge.

## Measuring and reporting

- Use the same inputs, recipe, and timing scope for serial and parallel runs; check outputs first.
- Native app timings exclude codecs. A full-program comparison needs load-to-save times for **both** versions.
- Cite reused code and datasets in your report. You must implement and explain the assigned parallel API.
- Projects 2/3 and the GPU kernels must be implemented by the group; use the reference code for
  understanding and checking, and cite any reuse.
