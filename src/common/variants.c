#include "variants.h"
#include "ppm_io.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const int WIDTHS[3] = {160, 320, 640};
static const int EFFECT_CODE[5] = {0, 1, 2, 3, 4}; /* filters[0] codes in image.c; 0 = none */
const char *const EFFECT_NAME[5] = {"none", "gaussian", "sharpen", "grayscale", "boxblur"};

void variants_init(Variant *vars, int n_src, int nv, const char *dir) {
    for (int s = 0; s < n_src; ++s)
        for (int v = 0; v < nv; ++v) {
            Variant *p = &vars[(size_t)s * nv + v];
            memset(p, 0, sizeof(*p));
            p->source = s;
            p->variant = v;
            p->width = WIDTHS[v % 3];
            p->brightness = ((v % 4) - 1) * 20;
            p->effect = v % 5;
            snprintf(p->file, sizeof(p->file), "%s/out-%03d-%03d.ppm", dir, s + 1, v + 1);
        }
}

void variant_generate(const StudioImage *src, Variant *p) {
    StudioOptions o = studio_options_default();
    o.resize_width = p->width;
    o.brightness = p->brightness;
    o.filters[0] = EFFECT_CODE[p->effect];

    StudioImage out = {0};
    int st = studio_image_process(src->pixels, src->width, src->height, &o, 1, &out);
    if (!st) {
        p->out_w = out.width;
        p->out_h = out.height;
        st = ppm_save(p->file, &out);
    }
    p->status = st;
    studio_image_free(&out);
}

int variants_verify(Variant *vars, size_t n) {
    int bad = 0;
    for (size_t i = 0; i < n; ++i) {
        StudioImage img;
        if (vars[i].status || ppm_load_output(vars[i].file, &img)) {
            vars[i].hash = 0;
            ++bad;
            continue;
        }
        vars[i].hash = ppm_hash(&img);
        if (img.width != vars[i].out_w || img.height != vars[i].out_h)
            ++bad;
        studio_image_free(&img);
    }
    return bad;
}

int variants_write_manifest(const char *path, const Variant *vars, size_t n) {
    FILE *m = fopen(path, "w");
    if (!m)
        return 1;
    fprintf(m, "file,source,variant,out_width,out_height,brightness,effect,thread,hash\n");
    for (size_t i = 0; i < n; ++i)
        fprintf(m, "%s,%d,%d,%d,%d,%d,%s,%d,%016llx\n", vars[i].file, vars[i].source + 1,
                vars[i].variant + 1, vars[i].out_w, vars[i].out_h, vars[i].brightness,
                EFFECT_NAME[vars[i].effect], vars[i].thread, (unsigned long long)vars[i].hash);
    return fclose(m) != 0;
}

static int cmp_double(const void *a, const void *b) {
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

double median_of(const double *values, int n) {
    if (n < 1)
        return 0;
    double *copy = malloc((size_t)n * sizeof(double));
    if (!copy)
        return values[0];
    memcpy(copy, values, (size_t)n * sizeof(double));
    qsort(copy, (size_t)n, sizeof(double), cmp_double);
    double m = n % 2 ? copy[n / 2] : (copy[n / 2 - 1] + copy[n / 2]) / 2;
    free(copy);
    return m;
}

double variants_run_sequential(char **inputs, int n_src, int nv, Variant *vars, int *failed_src) {
    *failed_src = -1;
    double t0 = studio_clock_ms(); /* timer starts before the first load */
    for (int s = 0; s < n_src; ++s) {
        StudioImage src;
        if (ppm_load(inputs[s], &src)) {
            *failed_src = s;
            break;
        }
        for (int v = 0; v < nv; ++v)
            variant_generate(&src, &vars[(size_t)s * nv + v]);
        studio_image_free(&src);
    }
    return studio_clock_ms() - t0; /* ...and stops after the last save */
}
