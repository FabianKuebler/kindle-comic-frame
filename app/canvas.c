#define _POSIX_C_SOURCE 200809L
#include "canvas.h"
#include "fbink.h"
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"

/* Logical canvas (rotated as the user holds the device) and the screen size. */
static unsigned char *pixels;
static int canvas_w, canvas_h, screen_w, screen_h, orientation;

enum { FACE_EMOJI = FONT_COUNT, FACE_SYMBOLS, FACE_COUNT };
static const char *face_files[FACE_COUNT] = {
    "IBMPlexSans-Regular.ttf", "IBMPlexSans-SemiBold.ttf",
    "Literata-Regular.ttf", "Literata-SemiBold.ttf",
    "NotoEmoji-Regular.ttf", "DejaVuSans.ttf",
};
static unsigned char *face_data[FACE_COUNT];
static stbtt_fontinfo faces[FACE_COUNT];

int canvas_width(void) { return canvas_w; }
int canvas_height(void) { return canvas_h; }
int canvas_orientation(void) { return orientation; }

void canvas_set_orientation(int value)
{
    orientation = value >= 0 && value < ORIENT_COUNT ? value : ORIENT_PORTRAIT;
    int sideways = orientation == ORIENT_LANDSCAPE || orientation == ORIENT_LANDSCAPE_FLIPPED;
    int w = sideways ? screen_h : screen_w, h = sideways ? screen_w : screen_h;
    if (w != canvas_w || h != canvas_h || !pixels) {
        free(pixels);
        canvas_w = w; canvas_h = h;
        pixels = malloc((size_t)w * h);
    }
    canvas_clear();
}

static void to_screen(int x, int y, int *px, int *py)
{
    switch (orientation) {
        case ORIENT_LANDSCAPE: *px = screen_w - 1 - y; *py = x; break;
        case ORIENT_PORTRAIT_FLIPPED: *px = screen_w - 1 - x; *py = screen_h - 1 - y; break;
        case ORIENT_LANDSCAPE_FLIPPED: *px = y; *py = screen_h - 1 - x; break;
        default: *px = x; *py = y; break;
    }
}

void canvas_from_screen(int px, int py, int *x, int *y)
{
    switch (orientation) {
        case ORIENT_LANDSCAPE: *x = py; *y = screen_w - 1 - px; break;
        case ORIENT_PORTRAIT_FLIPPED: *x = screen_w - 1 - px; *y = screen_h - 1 - py; break;
        case ORIENT_LANDSCAPE_FLIPPED: *x = screen_h - 1 - py; *y = px; break;
        default: *x = px; *y = py; break;
    }
}

static unsigned char *read_file(const char *path, size_t *size)
{
    FILE *file = fopen(path, "rb");
    if (!file) return NULL;
    if (fseek(file, 0, SEEK_END) != 0) { fclose(file); return NULL; }
    long length = ftell(file);
    if (length <= 0 || length > 2 * 1024 * 1024 || fseek(file, 0, SEEK_SET) != 0) {
        fclose(file); return NULL;
    }
    unsigned char *data = malloc((size_t)length);
    if (!data) { fclose(file); return NULL; }
    if (fread(data, 1, (size_t)length, file) != (size_t)length) {
        free(data); fclose(file); return NULL;
    }
    fclose(file);
    *size = (size_t)length;
    return data;
}

int canvas_begin(int width, int height)
{
    const char *dir = getenv("KT_FONT_DIR");
    screen_w = width; screen_h = height;
    for (int i = 0; i < FACE_COUNT; i++) {
        char path[512];
        size_t size = 0;
        snprintf(path, sizeof path, "%s/%s", dir && *dir ? dir : "assets/fonts", face_files[i]);
        face_data[i] = read_file(path, &size);
        if (!face_data[i] || !stbtt_InitFont(&faces[i], face_data[i], 0)) {
            fprintf(stderr, "canvas: cannot load %s\n", path);
            return -1;
        }
    }
    canvas_set_orientation(ORIENT_PORTRAIT);
    return pixels ? 0 : -1;
}

void canvas_end(void)
{
    free(pixels); pixels = NULL;
    for (int i = 0; i < FACE_COUNT; i++) { free(face_data[i]); face_data[i] = NULL; }
}

void canvas_clear(void)
{
    if (pixels) memset(pixels, 255, (size_t)canvas_w * canvas_h);
}

void canvas_fill(int x, int y, int w, int h, unsigned char gray)
{
    if (!pixels || w <= 0 || h <= 0) return;
    int x2 = x + w, y2 = y + h;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x2 > canvas_w) x2 = canvas_w;
    if (y2 > canvas_h) y2 = canvas_h;
    if (x2 <= x || y2 <= y) return;
    for (int row = y; row < y2; row++)
        memset(pixels + row * canvas_w + x, gray, (size_t)(x2 - x));
}

void canvas_round_box(int x, int y, int w, int h, int radius,
                      unsigned char gray, int filled)
{
    if (w <= 0 || h <= 0 || radius < 1) return;
    if (radius > w / 2) radius = w / 2;
    if (radius > h / 2) radius = h / 2;
    for (int row = 0; row < h; row++) {
        int edge = row < radius ? radius - row :
                   row >= h - radius ? row - (h - radius - 1) : 0;
        int inset = edge ? radius - (int)sqrtf((float)(radius * radius - edge * edge)) : 0;
        if (filled) canvas_fill(x + inset, y + row, w - 2 * inset, 1, gray);
        else {
            if (row < 2 || row >= h - 2)
                canvas_fill(x + inset, y + row, w - 2 * inset, 1, gray);
            else {
                canvas_fill(x + inset, y + row, 2, 1, gray);
                canvas_fill(x + w - inset - 2, y + row, 2, 1, gray);
            }
        }
    }
}

static void blend(int x, int y, int covered, unsigned char gray)
{
    if (x < 0 || y < 0 || x >= canvas_w || y >= canvas_h || covered <= 0) return;
    unsigned char *pixel = pixels + y * canvas_w + x;
    *pixel = (unsigned char)((*pixel * (16 - covered) + gray * covered) / 16);
}

static float segment_distance(float px, float py, float x0, float y0,
                              float x1, float y1)
{
    float dx = x1 - x0, dy = y1 - y0, length = dx * dx + dy * dy;
    float t = length > 0 ? ((px - x0) * dx + (py - y0) * dy) / length : 0;
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    float ex = px - (x0 + t * dx), ey = py - (y0 + t * dy);
    return sqrtf(ex * ex + ey * ey);
}

void canvas_segment(float x0, float y0, float x1, float y1, float width,
                    unsigned char gray)
{
    if (!pixels || width <= 0) return;
    float half = width / 2;
    int left = (int)floorf(fminf(x0, x1) - half), right = (int)ceilf(fmaxf(x0, x1) + half);
    int top = (int)floorf(fminf(y0, y1) - half), bottom = (int)ceilf(fmaxf(y0, y1) + half);
    for (int y = top; y <= bottom; y++)
        for (int x = left; x <= right; x++) {
            int covered = 0;
            for (int sy = 0; sy < 4; sy++) for (int sx = 0; sx < 4; sx++)
                if (segment_distance(x + (sx + 0.5f) / 4, y + (sy + 0.5f) / 4,
                                     x0, y0, x1, y1) <= half)
                    covered++;
            blend(x, y, covered, gray);
        }
}

void canvas_disc(float center_x, float center_y, float radius, unsigned char gray)
{
    canvas_segment(center_x, center_y, center_x, center_y, radius * 2, gray);
}

void canvas_chevron(int center_x, int center_y, int half_width, int height,
                    int up, float width)
{
    float tip = up ? center_y - height / 2.0f : center_y + height / 2.0f;
    float base = up ? center_y + height / 2.0f : center_y - height / 2.0f;
    canvas_segment(center_x - half_width, base, center_x, tip, width, 20);
    canvas_segment(center_x, tip, center_x + half_width, base, width, 20);
}

void canvas_gear(int center_x, int center_y, int radius)
{
    if (!pixels || radius < 6) return;
    float scale = radius / 16.0f;
    for (int y = center_y - radius; y <= center_y + radius; y++) {
        if (y < 0 || y >= canvas_h) continue;
        for (int x = center_x - radius; x <= center_x + radius; x++) {
            if (x < 0 || x >= canvas_w) continue;
            int covered = 0;
            for (int sy = 0; sy < 4; sy++) for (int sx = 0; sx < 4; sx++) {
                float dx = (x + (sx + 0.5f) / 4 - center_x) / scale;
                float dy = (y + (sy + 0.5f) / 4 - center_y) / scale;
                float distance = sqrtf(dx * dx + dy * dy);
                float tooth = cosf(10.0f * atan2f(dy, dx));
                float outer = tooth > 0.42f ? 16.0f : 12.8f;
                if (distance >= 4.8f && distance <= outer) covered++;
            }
            unsigned char *pixel = pixels + y * canvas_w + x;
            *pixel = (unsigned char)((*pixel * (16 - covered) + 20 * covered) / 16);
        }
    }
}

static int utf8_next(const unsigned char **cursor)
{
    const unsigned char *s = *cursor;
    if (!*s) return 0;
    int code = *s++;
    if (code >= 0xF0 && (s[0] & 0xC0) == 0x80 &&
        (s[1] & 0xC0) == 0x80 && (s[2] & 0xC0) == 0x80) {
        code = ((code & 7) << 18) | ((s[0] & 63) << 12) |
               ((s[1] & 63) << 6) | (s[2] & 63); s += 3;
    } else if (code >= 0xE0 && (s[0] & 0xC0) == 0x80 && (s[1] & 0xC0) == 0x80) {
        code = ((code & 15) << 12) | ((s[0] & 63) << 6) | (s[1] & 63); s += 2;
    } else if (code >= 0xC0 && (s[0] & 0xC0) == 0x80) {
        code = ((code & 31) << 6) | (s[0] & 63); s++;
    }
    *cursor = s;
    return code;
}

/* Characters that only modify an emoji; without text shaping they are dropped. */
static int is_invisible(int cp)
{
    return cp == 0x200B || cp == 0x200C || cp == 0x200D || cp == 0x2060 || cp == 0xFEFF ||
           (cp >= 0xFE00 && cp <= 0xFE0F) || (cp >= 0x1F3FB && cp <= 0x1F3FF) ||
           (cp >= 0xE0000 && cp <= 0xE007F);
}

/* The font that has the glyph: the requested one, then emoji, then symbols. */
static stbtt_fontinfo *face_for(int font, int cp)
{
    if (is_invisible(cp)) return NULL;
    if (stbtt_FindGlyphIndex(&faces[font], cp)) return &faces[font];
    if (stbtt_FindGlyphIndex(&faces[FACE_EMOJI], cp)) return &faces[FACE_EMOJI];
    if (stbtt_FindGlyphIndex(&faces[FACE_SYMBOLS], cp)) return &faces[FACE_SYMBOLS];
    return NULL;
}

/* Walks the text; with draw set it also paints the glyphs. Returns the width. */
static float run_text(const char *value, int size, int font, int draw, float pen,
                      int x, int y, int w, int h, int white)
{
    stbtt_fontinfo *main_face = &faces[font], *previous_face = NULL;
    float main_scale = stbtt_ScaleForPixelHeight(main_face, size), start = pen;
    int ascent, descent, gap, previous = 0, cp;
    const unsigned char *cursor = (const unsigned char *)value;
    stbtt_GetFontVMetrics(main_face, &ascent, &descent, &gap);
    float baseline = y + (h - size) / 2.0f + ascent * main_scale;
    while ((cp = utf8_next(&cursor))) {
        stbtt_fontinfo *face = face_for(font, cp);
        if (!face) continue;
        float scale = face == main_face ? main_scale : stbtt_ScaleForPixelHeight(face, size);
        if (previous && face == previous_face)
            pen += stbtt_GetCodepointKernAdvance(face, previous, cp) * scale;
        if (draw) {
            int gx, gy, gw, gh;
            unsigned char *bitmap = stbtt_GetCodepointBitmap(face, 0, scale, cp, &gw, &gh, &gx, &gy);
            int left = (int)(pen + gx + 0.5f), top = (int)(baseline + gy + 0.5f);
            for (int row = 0; bitmap && row < gh; row++) {
                int py = top + row;
                if (py < y || py >= y + h || py < 0 || py >= canvas_h) continue;
                for (int col = 0; col < gw; col++) {
                    int px = left + col;
                    if (px < x || px >= x + w || px < 0 || px >= canvas_w) continue;
                    unsigned alpha = bitmap[row * gw + col];
                    unsigned char *dst = pixels + py * canvas_w + px;
                    *dst = (unsigned char)((*dst * (255 - alpha) + (white ? 255 : 0) * alpha) / 255);
                }
            }
            stbtt_FreeBitmap(bitmap, NULL);
        }
        int advance, bearing;
        stbtt_GetCodepointHMetrics(face, cp, &advance, &bearing);
        pen += advance * scale;
        previous = cp; previous_face = face;
        if (draw && pen > x + w) break;
    }
    return pen - start;
}

int canvas_text_width(const char *value, int size, int font)
{
    if (!pixels || !value || size <= 0) return 0;
    return (int)ceilf(run_text(value, size, font, 0, 0, 0, 0, 0, 0, 0));
}

void canvas_text(const char *value, int x, int y, int w, int h, int size,
                 int font, int align, int white)
{
    if (!pixels || !value || !*value || w <= 0 || h <= 0) return;
    float pen = x;
    if (align) {
        float width = run_text(value, size, font, 0, 0, 0, 0, 0, 0, 0);
        pen = x + (align == 1 ? (w - width) / 2 : w - width);
        if (pen < x) pen = x;
    }
    run_text(value, size, font, 1, pen, x, y, w, h, white);
}

void canvas_image_part(const unsigned char *gray, int stride, int source_w, int source_h,
                       int x, int y, int w, int h, int stretch)
{
    float low = 0, gain = 1;
    if (!pixels || !gray || source_w <= 0 || source_h <= 0 || w <= 0 || h <= 0 ||
        x < 0 || y < 0 || x + w > canvas_w || y + h > canvas_h) return;
    if (stretch) {
        /* The panel is dull: spread the photo's grays over its whole range,
         * leaving out the darkest and the brightest hundredth. */
        unsigned long counts[256] = {0}, total = 0, seen = 0;
        int dark = 0, bright = 255;
        for (int sy = 0; sy < source_h; sy += 2)
            for (int sx = 0; sx < source_w; sx += 2) { counts[gray[(size_t)sy * stride + sx]]++; total++; }
        for (seen = 0; dark < 255 && seen + counts[dark] < total / 100; dark++) seen += counts[dark];
        for (seen = 0; bright > 0 && seen + counts[bright] < total / 100; bright--) seen += counts[bright];
        if (bright - dark >= 40) { low = (float)dark; gain = 255.0f / (float)(bright - dark); }
    }
    /* Area-average scaling, then Floyd-Steinberg to the 16 grays of the panel. */
    float *row_error = calloc((size_t)w + 2, sizeof(float));
    float *next_error = calloc((size_t)w + 2, sizeof(float));
    if (!row_error || !next_error) { free(row_error); free(next_error); return; }
    for (int row = 0; row < h; row++) {
        int sy0 = (int)((long)row * source_h / h), sy1 = (int)((long)(row + 1) * source_h / h);
        if (sy1 <= sy0) sy1 = sy0 + 1;
        memset(next_error, 0, ((size_t)w + 2) * sizeof(float));
        for (int col = 0; col < w; col++) {
            int sx0 = (int)((long)col * source_w / w), sx1 = (int)((long)(col + 1) * source_w / w);
            if (sx1 <= sx0) sx1 = sx0 + 1;
            unsigned sum = 0;
            for (int sy = sy0; sy < sy1; sy++)
                for (int sx = sx0; sx < sx1; sx++) sum += gray[(size_t)sy * stride + sx];
            float value = (float)sum / (float)((sy1 - sy0) * (sx1 - sx0));
            value = (value - low) * gain;
            if (value < 0) value = 0;
            if (value > 255) value = 255;
            value += row_error[col + 1];
            int level = (int)(value / 17.0f + 0.5f);
            if (level < 0) level = 0;
            if (level > 15) level = 15;
            float error = value - level * 17.0f;
            pixels[(size_t)(y + row) * canvas_w + x + col] = (unsigned char)(level * 17);
            row_error[col + 2] += error * 7 / 16;
            next_error[col] += error * 3 / 16;
            next_error[col + 1] += error * 5 / 16;
            next_error[col + 2] += error * 1 / 16;
        }
        float *swap = row_error; row_error = next_error; next_error = swap;
    }
    free(row_error); free(next_error);
}

void canvas_image(const unsigned char *gray, int source_w, int source_h,
                  int x, int y, int w, int h)
{
    canvas_image_part(gray, source_w, source_w, source_h, x, y, w, h, 0);
}

static int dump_pgm(const char *path)
{
    FILE *file = fopen(path, "wb");
    if (!file) return -1;
    fprintf(file, "P5\n%d %d\n255\n", canvas_w, canvas_h);
    size_t size = (size_t)canvas_w * canvas_h;
    int result = fwrite(pixels, 1, size, file) == size ? 0 : -1;
    if (fclose(file) != 0) result = -1;
    return result;
}

int canvas_screen_size(int *width, int *height)
{
    FBInkConfig config = {0};
    FBInkState state = {0};
    config.is_quiet = true;
    int fd = fbink_open();
    if (fd < 0 || fbink_init(fd, &config) < 0) { if (fd >= 0) fbink_close(fd); return -1; }
    fbink_get_state(&config, &state);
    fbink_close(fd);
    *width = (int)state.view_width; *height = (int)state.view_height;
    return *width > 0 && *height > 0 ? 0 : -1;
}

/* What the screen shows, as far as this program knows. */
static unsigned long long shown_hash;
static int shown_orientation = -1;

/* Something else may have drawn on the screen: the next picture is drawn
 * even when it equals the last one. */
void canvas_forget(void) { shown_orientation = -1; }

int canvas_present(int flashing)
{
    unsigned long long hash = 1469598103934665603ULL;
    if (!pixels) return -1;
    const char *dump = getenv("KT_CANVAS_PGM");
    if (dump && *dump) return dump_pgm(dump);
    {
        /* The same picture again (a page that polls a state, chats still
         * loading behind a comic): spare the screen the refresh. */
        size_t count = (size_t)canvas_w * canvas_h;
        for (size_t i = 0; i < count; i++) hash = (hash ^ pixels[i]) * 1099511628211ULL;
        if (!flashing && hash == shown_hash && orientation == shown_orientation) return 0;
    }
    unsigned char *rotated = pixels;
    if (orientation != ORIENT_PORTRAIT) {
        rotated = malloc((size_t)screen_w * screen_h);
        if (!rotated) return -1;
        for (int y = 0; y < canvas_h; y++)
            for (int x = 0; x < canvas_w; x++) {
                int px, py;
                to_screen(x, y, &px, &py);
                rotated[(size_t)py * screen_w + px] = pixels[(size_t)y * canvas_w + x];
            }
    }
    FBInkConfig config = {0};
    config.is_quiet = true; config.no_refresh = true;
    int fd = fbink_open();
    int result = fd < 0 ? -1 : fbink_init(fd, &config);
    if (result >= 0)
        result = fbink_print_raw_data(fd, rotated, screen_w, screen_h,
                                      (size_t)screen_w * screen_h, 0, 0, &config);
    if (result >= 0) {
        config.no_refresh = false; config.is_flashing = flashing != 0;
        result = fbink_refresh(fd, 0, 0, 0, 0, &config);
    }
    if (fd >= 0) fbink_close(fd);
    if (rotated != pixels) free(rotated);
    /* Remembered only when it reached the screen: a failed draw is tried again. */
    if (result >= 0) { shown_hash = hash; shown_orientation = orientation; }
    else shown_orientation = -1;
    return result;
}
