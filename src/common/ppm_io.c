#include "ppm_io.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h> /* _mkdir */
#else
#include <sys/stat.h> /* mkdir */
#endif

static int token(FILE *file, char *out, size_t capacity) {
    int c;
    do {
        c = fgetc(file);
        if (c == '#')
            while (c != '\n' && c != EOF)
                c = fgetc(file);
    } while (c != EOF && isspace(c));

    size_t n = 0;
    while (c != EOF && !isspace(c)) {
        if (n + 1 >= capacity)
            return 0;
        out[n++] = (char)c;
        c = fgetc(file);
    }
    out[n] = 0;
    if (c == '\r') {
        int next = fgetc(file);
        if (next != '\n' && next != EOF)
            ungetc(next, file);
    }
    return n > 0;
}

static int load_impl(const char *path, StudioImage *image, int input_limits) {
    memset(image, 0, sizeof(*image));
    FILE *f = fopen(path, "rb");
    if (!f)
        return 1;

    char word[32];
    int w, h, status = 1;
    if (!token(f, word, 32) || strcmp(word, "P6"))
        goto done;
    if (!token(f, word, 32))
        goto done;
    w = atoi(word);
    if (!token(f, word, 32))
        goto done;
    h = atoi(word);
    if (!token(f, word, 32) || strcmp(word, "255"))
        goto done;

    if (input_limits) {
        /* Same limits the pixel library accepts for its inputs. */
        StudioOptions defaults = studio_options_default();
        int ow, oh;
        if (studio_target_dimensions(w, h, &defaults, &ow, &oh))
            goto done;
    } else if (w < 1 || h < 1 || (long long)w * h > 100000000LL) {
        goto done;
    }

    image->width = w;
    image->height = h;
    image->pixels = (unsigned char *)malloc((size_t)w * h * 3);
    if (image->pixels && fread(image->pixels, 1, (size_t)w * h * 3, f) == (size_t)w * h * 3)
        status = 0;

done:
    fclose(f);
    if (status)
        studio_image_free(image);
    return status;
}

int ppm_load(const char *path, StudioImage *image) {
    return load_impl(path, image, 1);
}

int ppm_load_output(const char *path, StudioImage *image) {
    return load_impl(path, image, 0);
}

int ppm_save(const char *path, const StudioImage *image) {
    FILE *f = fopen(path, "wb");
    if (!f)
        return 1;
    fprintf(f, "P6\n%d %d\n255\n", image->width, image->height);
    size_t bytes = (size_t)image->width * image->height * 3;
    int failed = fwrite(image->pixels, 1, bytes, f) != bytes;
    failed |= fclose(f) != 0;
    return failed;
}

static int make_one_dir(const char *path) {
#ifdef _WIN32
    int r = _mkdir(path);
#else
    int r = mkdir(path, 0777);
#endif
    return r == 0 || errno == EEXIST ? 0 : 1;
}

int make_dir(const char *path) {
    char buf[1024];
    size_t n = strlen(path);
    if (n == 0 || n >= sizeof buf)
        return 1;
    memcpy(buf, path, n + 1);
    /* Create each parent first (like mkdir -p); skip a leading separator / drive root. */
    for (size_t i = 1; i < n; ++i)
        if ((buf[i] == '/' || buf[i] == '\\') && buf[i - 1] != ':') {
            char saved = buf[i];
            buf[i] = 0;
            make_one_dir(buf);
            buf[i] = saved;
        }
    return make_one_dir(buf);
}

uint64_t ppm_hash(const StudioImage *image) {
    uint64_t h = 1469598103934665603ULL;
    h = (h ^ (uint64_t)image->width) * 1099511628211ULL;
    h = (h ^ (uint64_t)image->height) * 1099511628211ULL;
    size_t bytes = (size_t)image->width * image->height * 3;
    for (size_t i = 0; i < bytes; ++i)
        h = (h ^ image->pixels[i]) * 1099511628211ULL;
    return h;
}
