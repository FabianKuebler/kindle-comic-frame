#ifndef KT_CANVAS_H
#define KT_CANVAS_H
/* 8-bit grayscale software canvas, presented through FBInk. */

enum { ORIENT_PORTRAIT, ORIENT_LANDSCAPE, ORIENT_PORTRAIT_FLIPPED,
       ORIENT_LANDSCAPE_FLIPPED, ORIENT_COUNT };
enum { FONT_SANS, FONT_SANS_BOLD, FONT_SERIF, FONT_SERIF_BOLD, FONT_COUNT };
enum { ALIGN_LEFT, ALIGN_CENTER, ALIGN_RIGHT };

int canvas_screen_size(int *width, int *height);
/* width/height: the screen as FBInk reports it (portrait). */
int canvas_begin(int width, int height);
void canvas_end(void);
void canvas_set_orientation(int orientation);
int canvas_orientation(void);
/* Maps a screen (touch) position to canvas coordinates. */
void canvas_from_screen(int px, int py, int *x, int *y);
int canvas_width(void);
int canvas_height(void);
void canvas_clear(void);
void canvas_fill(int x, int y, int w, int h, unsigned char gray);
void canvas_round_box(int x, int y, int w, int h, int radius,
                      unsigned char gray, int filled);
void canvas_gear(int center_x, int center_y, int radius);
void canvas_segment(float x0, float y0, float x1, float y1, float width,
                    unsigned char gray);
void canvas_disc(float center_x, float center_y, float radius, unsigned char gray);
void canvas_chevron(int center_x, int center_y, int half_width, int height,
                    int up, float width);
/* Glyphs missing in the font come from the emoji and symbol fonts. */
void canvas_text(const char *value, int x, int y, int w, int h, int size,
                 int font, int align, int white);
int canvas_text_width(const char *value, int size, int font);
/* Scales a grayscale image into the box and dithers it to 16 levels. */
void canvas_image(const unsigned char *gray, int source_w, int source_h,
                  int x, int y, int w, int h);
/* The same for a part of an image whose rows are `stride` bytes apart;
 * with `stretch` its grays are spread over the panel's whole range. */
void canvas_image_part(const unsigned char *gray, int stride, int source_w, int source_h,
                       int x, int y, int w, int h, int stretch);
/* KT_CANVAS_PGM=path writes a PGM instead of drawing to the screen. */
int canvas_present(int flashing);
void canvas_forget(void);
#endif
