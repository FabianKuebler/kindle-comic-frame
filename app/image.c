#include "app.h"

#include <stdlib.h>
#include <string.h>

/* stb_image carries clang-only pragmas. */
#pragma GCC diagnostic ignored "-Wunknown-pragmas"
#include <stdio.h>
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STBI_NO_LINEAR
#define STBI_NO_HDR
#include "stb_image.h"

static char cached_path[512];
static unsigned char *cached_pixels;
static int cached_w, cached_h;

const unsigned char *image_load(const char *path, int *width, int *height)
{
    if (!path || !*path) return NULL;
    if (!cached_pixels || strcmp(path, cached_path) != 0) {
        int channels;
        stbi_image_free(cached_pixels);
        cached_pixels = stbi_load(path, &cached_w, &cached_h, &channels, 1);
        snprintf(cached_path, sizeof cached_path, "%s", path);
    }
    *width = cached_w;
    *height = cached_h;
    return cached_pixels;
}
