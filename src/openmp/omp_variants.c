/* Project 4 - Parallel image generation with OpenMP tasks.
 *
 * Usage: omp_variants OUTDIR THREADS VARIANTS INPUT1.ppm [INPUT2.ppm ...]
 *   VARIANTS: variants per source image, 1..60 (>= 12 for the assignment).
 *   Env REPS (default 3): repetitions; the best time of each mode is reported.
 *
 * Runs the sequential generator and the task-based generator on the same inputs and
 * recipes, checks that every output is bit-identical, and prints the timing.
 * Files:  OUTDIR/seq/out-SSS-VVV.ppm   OUTDIR/omp/out-SSS-VVV.ppm   OUTDIR/omp/manifest.csv
 *
 * Variant parameters are a pure function of the variant index (deterministic):
 *   width      = {160,320,640}[v % 3]              output size (aspect preserved)
 *   brightness = ((v % 4) - 1) * 20                -20, 0, 20, 40
 *   effect     = {none, gaussian, sharpen, grayscale, box blur}[v % 5]
 * (v%3, v%4, v%5) is unique for v < 60, so all variants are distinct.
 *
 * Parallel design: ONE parallel region; the single thread loads each source and spawns
 * one task per variant, then taskwait. Tasks share the read-only source image and write
 * to their own Variant record plus their own output buffer (allocated by
 * studio_image_process), so no locking is needed. */

#include "ppm_io.h"

#include <omp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#define MAX_VARIANTS 60

static const int WIDTHS[3] = {160, 320, 640};
static const int EFFECT_CODE[5] = {0, 1, 2, 3, 4}; /* filters[0] codes; 0 = no filter */
static const char *EFFECT_NAME[5] = {"none", "gaussian", "sharpen", "grayscale", "boxblur"};

typedef struct {
    int source, variant;       /* 0-based indices */
    int width, brightness, effect;
    int out_w, out_h;
    int status;                /* 0 = ok */
    uint64_t hash;             /* FNV-1a of the produced pixels */
    char file[4096];           /* unique output filename */
} Variant;

static void make_params(Variant *p, int source, int v, const char *dir) {
    p->source = source;
    p->variant = v;
    p->width = WIDTHS[v % 3];
    p->brightness = ((v % 4) - 1) * 20;
    p->effect = v % 5;
    p->status = 0;
    p->hash = 0;
    snprintf(p->file, sizeof(p->file), "%s/out-%03d-%03d.ppm", dir, source + 1, v + 1);
}

/* Generates one variant. Reads `src` only; owns its result buffer. Thread-safe. */
static void generate(const StudioImage *src, Variant *p) {
    StudioOptions o = studio_options_default();
    o.resize_width = p->width;
    o.brightness = p->brightness;
    o.filters[0] = EFFECT_CODE[p->effect];

    StudioImage out = {0};
    int st = studio_image_process(src->pixels, src->width, src->height, &o, 1, &out);
    if (!st) {
        p->out_w = out.width;
        p->out_h = out.height;
        p->hash = ppm_hash(&out);
        st = ppm_save(p->file, &out);
    }
    p->status = st;
    studio_image_free(&out);
}

/* Both modes time the same interval: first load -> last save. */
static double run_sequential(char **inputs, int n_src, int nv, const char *dir, Variant *vars) {
    double t0 = studio_clock_ms();
    for (int s = 0; s < n_src; ++s) {
        StudioImage src;
        if (ppm_load(inputs[s], &src)) {
            fprintf(stderr, "Cannot load %s\n", inputs[s]);
            exit(1);
        }
        for (int v = 0; v < nv; ++v) {
            Variant *p = &vars[s * nv + v];
            make_params(p, s, v, dir);
            generate(&src, p);
        }
        studio_image_free(&src);
    }
    return studio_clock_ms() - t0;
}

static double run_tasks(char **inputs, int n_src, int nv, const char *dir, Variant *vars,
                        int threads) {
    StudioImage *srcs = calloc((size_t)n_src, sizeof(StudioImage));
    int load_failed = 0;
    double t0 = studio_clock_ms();

#pragma omp parallel num_threads(threads)
#pragma omp single
    {
        for (int s = 0; s < n_src && !load_failed; ++s) {
            if (ppm_load(inputs[s], &srcs[s])) {
                load_failed = s + 1;
                break;
            }
            const StudioImage *src = &srcs[s]; /* shared, read-only after this point */
            for (int v = 0; v < nv; ++v) {
                Variant *p = &vars[s * nv + v]; /* private slot for this task's results */
                make_params(p, s, v, dir);
#pragma omp task firstprivate(src, p)
                generate(src, p);
            }
        }
#pragma omp taskwait /* all variants of all sources are finished past this point */
    }

    double ms = studio_clock_ms() - t0;
    if (load_failed) {
        fprintf(stderr, "Cannot load %s\n", inputs[load_failed - 1]);
        exit(1);
    }
    for (int s = 0; s < n_src; ++s)
        studio_image_free(&srcs[s]);
    free(srcs);
    return ms;
}

int main(int argc, char **argv) {
    if (argc < 5) {
        fprintf(stderr, "Usage: omp_variants OUTDIR THREADS VARIANTS INPUT1.ppm [INPUT2.ppm ...]\n");
        return 1;
    }
    const char *outdir = argv[1];
    int threads = atoi(argv[2]), nv = atoi(argv[3]);
    int n_src = argc - 4;
    char **inputs = argv + 4;
    if (threads < 1 || nv < 1 || nv > MAX_VARIANTS) {
        fprintf(stderr, "THREADS must be >= 1 and VARIANTS in 1..%d\n", MAX_VARIANTS);
        return 1;
    }
    int reps = getenv("REPS") ? atoi(getenv("REPS")) : 3;
    if (reps < 1)
        reps = 1;

    char seq_dir[4096], omp_dir[4096];
    snprintf(seq_dir, sizeof seq_dir, "%s/seq", outdir);
    snprintf(omp_dir, sizeof omp_dir, "%s/omp", outdir);
    mkdir(outdir, 0777);
    mkdir(seq_dir, 0777);
    mkdir(omp_dir, 0777);

    size_t total = (size_t)n_src * nv;
    Variant *seq = calloc(total, sizeof(Variant)), *par = calloc(total, sizeof(Variant));

    double best_seq = 1e300, best_par = 1e300;
    for (int r = 0; r < reps; ++r) {
        double t = run_sequential(inputs, n_src, nv, seq_dir, seq);
        if (t < best_seq)
            best_seq = t;
        t = run_tasks(inputs, n_src, nv, omp_dir, par, threads);
        if (t < best_par)
            best_par = t;
    }

    int bad = 0;
    for (size_t i = 0; i < total; ++i)
        if (seq[i].status || par[i].status || seq[i].hash != par[i].hash ||
            seq[i].out_w != par[i].out_w || seq[i].out_h != par[i].out_h)
            ++bad;

    char manifest[4096];
    snprintf(manifest, sizeof manifest, "%s/manifest.csv", omp_dir);
    FILE *m = fopen(manifest, "w");
    if (m) {
        fprintf(m, "file,source,variant,out_width,out_height,brightness,effect,hash\n");
        for (size_t i = 0; i < total; ++i)
            fprintf(m, "%s,%d,%d,%d,%d,%d,%s,%016llx\n", par[i].file, par[i].source + 1,
                    par[i].variant + 1, par[i].out_w, par[i].out_h, par[i].brightness,
                    EFFECT_NAME[par[i].effect], (unsigned long long)par[i].hash);
        fclose(m);
    }

    printf("sources=%d variants/source=%d outputs=%zu threads=%d | seq %.1f ms | omp tasks %.1f ms | "
           "speedup %.2fx | %s\n",
           n_src, nv, total, threads, best_seq, best_par, best_seq / best_par,
           bad ? "MISMATCH" : "outputs identical");
    free(seq);
    free(par);
    return bad ? 2 : 0;
}
