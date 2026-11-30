/* Conformance test against the Creative Space operation examples for Project 4
 * (dataset.json, assignments.app4): input "constant" (17x13, every pixel = 30,60,90),
 * resize_width in {160,320,640} x brightness in {-20,-10,0,10}; each expected output pixel
 * is the constant colour + brightness. Every pixel of every output is checked, borders
 * included, and the output width must equal resize_width.
 *
 * Usage: check_app4 inputs/constant.ppm */

#include "ppm_io.h"

#include <stdio.h>

static const struct {
    int width, brightness;
    unsigned char expected[3];
} CASES[12] = {
    {160, -20, {10, 40, 70}},  {320, -20, {10, 40, 70}},  {640, -20, {10, 40, 70}},
    {160, -10, {20, 50, 80}},  {320, -10, {20, 50, 80}},  {640, -10, {20, 50, 80}},
    {160, 0, {30, 60, 90}},    {320, 0, {30, 60, 90}},    {640, 0, {30, 60, 90}},
    {160, 10, {40, 70, 100}},  {320, 10, {40, 70, 100}},  {640, 10, {40, 70, 100}},
};

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "Usage: check_app4 constant.ppm\n");
        return 1;
    }
    StudioImage src;
    if (ppm_load(argv[1], &src)) {
        fprintf(stderr, "Cannot load %s\n", argv[1]);
        return 1;
    }

    int failures = 0;
    for (int k = 0; k < 12; ++k) {
        StudioOptions o = studio_options_default();
        o.resize_width = CASES[k].width;
        o.brightness = CASES[k].brightness;
        StudioImage out = {0};
        int st = studio_image_process(src.pixels, src.width, src.height, &o, 1, &out);
        long wrong = 0, pixels = (long)out.width * out.height;
        if (!st)
            for (long p = 0; p < pixels; ++p)
                for (int c = 0; c < 3; ++c)
                    wrong += out.pixels[p * 3 + c] != CASES[k].expected[c];
        int ok = !st && out.width == CASES[k].width && wrong == 0;
        printf("app4 case %2d: width %3d brightness %+4d -> %dx%d, %ld pixels, %ld wrong values: %s\n",
               k + 1, CASES[k].width, CASES[k].brightness, out.width, out.height, pixels, wrong,
               ok ? "PASS" : "FAIL");
        failures += !ok;
        studio_image_free(&out);
    }
    studio_image_free(&src);
    printf("%s (%d/12 cases passed)\n", failures ? "FAILED" : "ALL PASSED", 12 - failures);
    return failures ? 2 : 0;
}
