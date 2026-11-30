/* Project 4 - Parallel image generation with OpenMP tasks.
 *
 * Usage: omp_variants OUTDIR THREADS VARIANTS INPUT1.ppm [INPUT2.ppm ...]
 *   THREADS : OpenMP team size (num_threads clause).
 *   VARIANTS: variants per source image, 1..60 (>= 12 for the assignment).
 *   Env REPS (default 5): repetitions of each mode; MEDIAN times are reported.
 *
 * Runs the sequential generator and the task-based generator on the same inputs and
 * recipes (alternating, REPS times each), then - outside the timed interval - reloads every
 * saved file, checks that each parallel output is bit-identical to the sequential one, and
 * prints median time, speedup, throughput and how many tasks each thread ran.
 * Files: OUTDIR/seq/out-SSS-VVV.ppm  OUTDIR/omp/out-SSS-VVV.ppm  OUTDIR/{seq,omp}/manifest.csv
 * Variant parameters: see src/common/variants.h.
 *
 * Parallel design: ONE parallel region; a single thread loads each source and creates one
 * task per variant (firstprivate copies of the source pointer and the variant slot), then
 * taskwait. Tasks share the read-only source images and write only to their own Variant
 * record and their own output buffer (allocated by studio_image_process), so no locks are
 * needed. Sources are freed only after taskwait, when no task can still be reading them. */

#include "ppm_io.h"
#include "variants.h"

#include <omp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Timed from before the first load to after the last save (taskwait). */
static double run_tasks(char **inputs, int n_src, int nv, Variant *vars, int threads,
                        int *failed_src) {
    StudioImage *srcs = calloc((size_t)n_src, sizeof(StudioImage));
    if (!srcs) {
        *failed_src = 0;
        return 0;
    }
    int load_failed = -1;
    double t0 = studio_clock_ms();

#pragma omp parallel num_threads(threads)
#pragma omp single
    {
        for (int s = 0; s < n_src; ++s) {
            if (ppm_load(inputs[s], &srcs[s])) {
                load_failed = s;
                break;
            }
            const StudioImage *src = &srcs[s]; /* shared, read-only from here on */
            for (int v = 0; v < nv; ++v) {
                Variant *p = &vars[(size_t)s * nv + v]; /* this task's private result slot */
#pragma omp task firstprivate(src, p)
                {
                    p->thread = omp_get_thread_num();
                    variant_generate(src, p);
                }
            }
        }
#pragma omp taskwait /* every variant of every source is saved past this point */
    }

    double ms = studio_clock_ms() - t0;
    for (int s = 0; s < n_src; ++s)
        studio_image_free(&srcs[s]);
    free(srcs);
    *failed_src = load_failed;
    return ms;
}

int main(int argc, char **argv) {
    if (argc < 5) {
        fprintf(stderr,
                "Usage: omp_variants OUTDIR THREADS VARIANTS INPUT1.ppm [INPUT2.ppm ...]\n");
        return 1;
    }
    const char *outdir = argv[1];
    int threads = atoi(argv[2]), nv = atoi(argv[3]);
    int n_src = argc - 4;
    char **inputs = argv + 4;
    if (threads < 1 || threads > 256 || nv < 1 || nv > MAX_VARIANTS) {
        fprintf(stderr, "THREADS must be 1..256 and VARIANTS 1..%d\n", MAX_VARIANTS);
        return 1;
    }
    int reps = getenv("REPS") ? atoi(getenv("REPS")) : 5;
    if (reps < 1)
        reps = 1;

    /* ---- One-time setup, excluded from both timings ---- */
    char seq_dir[1024], omp_dir[1024];
    snprintf(seq_dir, sizeof seq_dir, "%s/seq", outdir);
    snprintf(omp_dir, sizeof omp_dir, "%s/omp", outdir);
    if (make_dir(outdir) || make_dir(seq_dir) || make_dir(omp_dir)) {
        fprintf(stderr, "Cannot create output directories under %s\n", outdir);
        return 1;
    }
    size_t total = (size_t)n_src * nv;
    Variant *seq = calloc(total, sizeof(Variant)), *par = calloc(total, sizeof(Variant));
    double *t_seq = calloc((size_t)reps, sizeof(double)), *t_par = calloc((size_t)reps, sizeof(double));
    if (!seq || !par || !t_seq || !t_par)
        return 1;

    /* ---- Measurements: alternate modes so both see the same machine conditions ---- */
    for (int r = 0; r < reps; ++r) {
        int failed;
        variants_init(seq, n_src, nv, seq_dir);
        t_seq[r] = variants_run_sequential(inputs, n_src, nv, seq, &failed);
        if (failed >= 0) {
            fprintf(stderr, "Cannot load %s\n", inputs[failed]);
            return 1;
        }
        variants_init(par, n_src, nv, omp_dir);
        t_par[r] = run_tasks(inputs, n_src, nv, par, threads, &failed);
        if (failed >= 0) {
            fprintf(stderr, "Cannot load %s\n", inputs[failed]);
            return 1;
        }
    }

    /* ---- Correctness check, outside the timed interval ---- */
    int bad = variants_verify(seq, total) + variants_verify(par, total);
    for (size_t i = 0; i < total; ++i)
        if (seq[i].hash != par[i].hash || seq[i].out_w != par[i].out_w ||
            seq[i].out_h != par[i].out_h)
            ++bad;

    char manifest[1100];
    snprintf(manifest, sizeof manifest, "%s/manifest.csv", seq_dir);
    variants_write_manifest(manifest, seq, total);
    snprintf(manifest, sizeof manifest, "%s/manifest.csv", omp_dir);
    variants_write_manifest(manifest, par, total);

    /* ---- Report ---- */
    StudioImage first;
    int src_w = 0, src_h = 0;
    if (!ppm_load(inputs[0], &first)) {
        src_w = first.width;
        src_h = first.height;
        studio_image_free(&first);
    }
    double ms_seq = median_of(t_seq, reps), ms_par = median_of(t_par, reps);
    double tput_seq = total / (ms_seq / 1000.0), tput_par = total / (ms_par / 1000.0);
    double min_s = t_seq[0], max_s = t_seq[0], min_p = t_par[0], max_p = t_par[0];
    for (int r = 1; r < reps; ++r) {
        min_s = t_seq[r] < min_s ? t_seq[r] : min_s;
        max_s = t_seq[r] > max_s ? t_seq[r] : max_s;
        min_p = t_par[r] < min_p ? t_par[r] : min_p;
        max_p = t_par[r] > max_p ? t_par[r] : max_p;
    }

    printf("sources=%d (first %dx%d) variants/source=%d outputs=%zu threads=%d reps=%d\n", n_src,
           src_w, src_h, nv, total, threads, reps);
    printf("  sequential : median %9.1f ms (min %.1f, max %.1f)  %8.2f variants/s\n", ms_seq,
           min_s, max_s, tput_seq);
    printf("  omp tasks  : median %9.1f ms (min %.1f, max %.1f)  %8.2f variants/s\n", ms_par,
           min_p, max_p, tput_par);
    printf("  speedup (median seq / median par) = %.2fx   efficiency = %.0f%%\n", ms_seq / ms_par,
           100.0 * ms_seq / ms_par / threads);

    int *per_thread = calloc((size_t)threads, sizeof(int));
    if (per_thread) {
        for (size_t i = 0; i < total; ++i)
            if (par[i].thread >= 0 && par[i].thread < threads)
                per_thread[par[i].thread]++;
        printf("  tasks per thread (last rep):");
        for (int t = 0; t < threads; ++t)
            printf(" %d", per_thread[t]);
        printf("\n");
        free(per_thread);
    }
    printf("  check: %s\n", bad ? "MISMATCH" : "all outputs identical to sequential");
    printf("RESULT,%d,%d,%d,%d,%d,%d,%.3f,%.3f,%.4f,%.3f,%.3f,%s\n", n_src, src_w, src_h, nv,
           threads, reps, ms_seq, ms_par, ms_seq / ms_par, tput_seq, tput_par, bad ? "FAIL" : "OK");

    free(seq);
    free(par);
    free(t_seq);
    free(t_par);
    return bad ? 2 : 0;
}
