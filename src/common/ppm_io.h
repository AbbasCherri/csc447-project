#ifndef PPM_IO_H
#define PPM_IO_H

#include "studio.h"
#include <stdint.h>

/* Binary RGB PPM (P6) helpers, copied from the sequential reference runner. Thread-safe
 * (no shared state): each call touches only its own FILE and image. */
int ppm_load(const char *path, StudioImage *image);
/* Like ppm_load but without the 10000-px input limit: used only to re-read generated outputs
 * for verification (a 1x17 source resized to width 640 is 640x10880). */
int ppm_load_output(const char *path, StudioImage *image);
int ppm_save(const char *path, const StudioImage *image);
/* FNV-1a over dimensions and pixels; used to prove parallel output == sequential output. */
uint64_t ppm_hash(const StudioImage *image);
/* Creates a directory and its parents (like mkdir -p). Returns 0 if it exists afterwards. Portable to
 * MSYS2/MinGW (_mkdir) and POSIX (mkdir 0777). */
int make_dir(const char *path);

#endif
