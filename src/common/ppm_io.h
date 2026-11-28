#ifndef PPM_IO_H
#define PPM_IO_H

#include "studio.h"
#include <stdint.h>

/* Binary RGB PPM (P6) helpers, copied from the sequential reference runner. Thread-safe
 * (no shared state): each call touches only its own FILE and image. */
int ppm_load(const char *path, StudioImage *image);
int ppm_save(const char *path, const StudioImage *image);
/* FNV-1a over dimensions and pixels; used to prove parallel output == sequential output. */
uint64_t ppm_hash(const StudioImage *image);

#endif
