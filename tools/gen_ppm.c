/* Deterministic synthetic test image: gen_ppm WIDTH HEIGHT SEED OUT.ppm */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

int main(int argc, char **argv) {
    if (argc != 5) {
        fprintf(stderr, "Usage: gen_ppm WIDTH HEIGHT SEED OUT.ppm\n");
        return 1;
    }
    int w = atoi(argv[1]), h = atoi(argv[2]);
    uint32_t s = (uint32_t)atoi(argv[3]) * 2654435761u + 1;
    FILE *f = fopen(argv[4], "wb");
    if (!f || w < 1 || h < 1)
        return 1;
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            s = s * 1664525u + 1013904223u;
            int n = (int)(s >> 28) - 8;
            int ring = ((x - w / 2) * (x - w / 2) + (y - h / 2) * (y - h / 2)) / (1 + w * h / 4000);
            unsigned char px[3] = {
                (unsigned char)((x * 255 / w + n + (ring & 1) * 40) & 255),
                (unsigned char)((y * 255 / h + n) & 255),
                (unsigned char)(((x + y) * 255 / (w + h) + n + (ring % 3) * 30) & 255)};
            fwrite(px, 1, 3, f);
        }
    return fclose(f) != 0;
}
