/* Project 4 - sequential variant generator (baseline). Compiled WITHOUT OpenMP.
 *
 * Usage: seq_variants OUTDIR VARIANTS INPUT1.ppm [INPUT2.ppm ...]
 *   Env REPS (default 5): repetitions; the MEDIAN time is reported.
 *
 * Same variants, same code path and same timing boundary as the task version in
 * omp_variants (see src/common/variants.h): load source -> for each variant resize,
 * brightness, effect, save. Writes OUTDIR/out-SSS-VVV.ppm and OUTDIR/manifest.csv, so its
 * outputs can be compared file-by-file with OUTDIR/omp of omp_variants. */

#include "ppm_io.h"
#include "variants.h"

#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv) {
    if (argc < 4) {
        fprintf(stderr, "Usage: seq_variants OUTDIR VARIANTS INPUT1.ppm [INPUT2.ppm ...]\n");
        return 1;
    }
    const char *outdir = argv[1];
    int nv = atoi(argv[2]), n_src = argc - 3;
    char **inputs = argv + 3;
    if (nv < 1 || nv > MAX_VARIANTS) {
        fprintf(stderr, "VARIANTS must be 1..%d\n", MAX_VARIANTS);
        return 1;
    }
    int reps = getenv("REPS") ? atoi(getenv("REPS")) : 5;
    if (reps < 1)
        reps = 1;

    /* One-time setup (excluded from timing). */
    if (make_dir(outdir)) {
        fprintf(stderr, "Cannot create %s\n", outdir);
        return 1;
    }
    size_t total = (size_t)n_src * nv;
    Variant *vars = calloc(total, sizeof(Variant));
    double *times = calloc((size_t)reps, sizeof(double));
    if (!vars || !times)
        return 1;

    for (int r = 0; r < reps; ++r) {
        int failed;
        variants_init(vars, n_src, nv, outdir);
        times[r] = variants_run_sequential(inputs, n_src, nv, vars, &failed);
        if (failed >= 0) {
            fprintf(stderr, "Cannot load %s\n", inputs[failed]);
            return 1;
        }
    }

    /* Correctness pass and manifest, outside the timed interval. */
    int bad = variants_verify(vars, total);
    char manifest[1100];
    snprintf(manifest, sizeof manifest, "%s/manifest.csv", outdir);
    variants_write_manifest(manifest, vars, total);

    double ms = median_of(times, reps);
    printf("sequential: sources=%d variants/source=%d outputs=%zu reps=%d | median %.1f ms | "
           "%.2f variants/s | %s\n",
           n_src, nv, total, reps, ms, total / (ms / 1000.0),
           bad ? "ERRORS (missing or unreadable output)" : "all outputs saved");
    free(vars);
    free(times);
    return bad ? 2 : 0;
}
