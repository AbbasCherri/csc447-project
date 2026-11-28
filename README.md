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
    ppm_io.[ch]   PPM load/save and checksum
  sequential/   reference.c        Sequential reference runner
  openmp/       omp_variants.c     Project 4: OpenMP tasks
  pthreads/     sched_pthreads.c   Project 5: Pthreads scheduling
tools/          gen_ppm.c          Synthetic test-image generator
docs/           PARALLEL.md        Details on the parallel programs
                index.html         Project page
Makefile
```

Build outputs go to `build/`; run outputs go to `run_out/` (both git-ignored).

## Build

Requires a C compiler (gcc/clang) with OpenMP and pthreads, on Linux/WSL.

```sh
make          # builds everything into build/
make clean
```

Manual build of just the reference:

```sh
cc -Isrc/common -std=c17 -D_POSIX_C_SOURCE=200809L -O2 -ffp-contract=off \
   src/common/image.c src/common/api.c src/common/ppm_io.c \
   src/sequential/reference.c -lm -o reference
```

A C++ alternative with the same sequential algorithms is also accepted by the course.

## Run

Generate inputs, run sequential and parallel versions, and print a comparison:

```sh
make run [IMAGES=4 WIDTH=1600 HEIGHT=1200 THREADS=4 VARIANTS=12]
make run INPUTS="a.ppm b.ppm"      # use your own images
```

Or run programs directly:

```sh
build/gen_ppm W H SEED out.ppm
mkdir outputs
build/reference outputs input.ppm [input2.ppm ...]
build/omp_variants OUTDIR THREADS VARIANTS in1.ppm [in2.ppm ...]
build/sched_pthreads OUTDIR P in1.ppm [in2.ppm ...]
```

The reference processes sources/variants sequentially and measures the full
load-to-save interval. Edit the recipe in `src/sequential/reference.c` to match
your experiment. Inputs must be binary RGB PPM (P6); convert PNG/JPEG with Pillow
or another image library. See [docs/PARALLEL.md](docs/PARALLEL.md) for the
parallel programs.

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
