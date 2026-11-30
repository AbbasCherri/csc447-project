#ifndef VARIANTS_H
#define VARIANTS_H

/* Project 4 variant definition shared by the sequential (seq_variants) and OpenMP-task
 * (omp_variants) generators, so both run byte-for-byte the same work.
 *
 * Variant parameters are a pure function of the variant index v (deterministic):
 *   width      = {160,320,640}[v % 3]       output width, aspect ratio preserved
 *   brightness = ((v % 4) - 1) * 20         -20, 0, +20, +40
 *   effect     = {none, gaussian, sharpen, grayscale, boxblur}[v % 5]
 * Since 3, 4 and 5 are pairwise coprime, (v%3, v%4, v%5) is unique for v < 60, so every
 * variant of a source is distinct. */

#include "studio.h"

#include <stddef.h>
#include <stdint.h>

#define MAX_VARIANTS 60

typedef struct {
    int source, variant;           /* 0-based indices */
    int width, brightness, effect; /* chosen parameters */
    int out_w, out_h;              /* produced size */
    int status;                    /* 0 = ok */
    int thread;                    /* OpenMP thread that ran the task (0 in sequential) */
    uint64_t hash;                 /* FNV-1a of the saved file, filled by variants_verify */
    char file[1024];               /* unique output filename */
} Variant;

extern const char *const EFFECT_NAME[5];

/* Fills the parameters and unique filename of every variant: vars[s*nv + v]. One-time setup,
 * done before the timer in both versions. */
void variants_init(Variant *vars, int n_src, int nv, const char *dir);

/* Generates one variant: resize -> brightness -> effect -> save. Reads `src` only and owns its
 * output buffer, so it is safe to run concurrently on a shared source. No hashing here. */
void variant_generate(const StudioImage *src, Variant *p);

/* Correctness pass (run after the timer): reloads every saved file, records its hash and
 * checks its size against out_w/out_h. Returns the number of failed variants. */
int variants_verify(Variant *vars, size_t n);

/* Writes file,source,variant,out_width,out_height,brightness,effect,thread,hash. */
int variants_write_manifest(const char *path, const Variant *vars, size_t n);

/* Sequential baseline: one source at a time, one variant at a time, no threads. Timed from
 * before the first load to after the last save; returns elapsed ms. On a load failure sets
 * *failed_src to its index (else -1). */
double variants_run_sequential(char **inputs, int n_src, int nv, Variant *vars, int *failed_src);

/* Median of n values (sorts a copy). */
double median_of(const double *values, int n);

#endif
