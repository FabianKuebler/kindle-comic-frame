/* Host-only FBInk stand-in: canvas previews use GUEST_COUNTER_CANVAS_PGM. */
#include "fbink.h"
#include <string.h>

int fbink_open(void) { return -1; }
int fbink_close(int fbfd) { (void)fbfd; return 0; }
int fbink_init(int fbfd, const FBInkConfig *cfg) { (void)fbfd; (void)cfg; return -1; }
void fbink_get_state(const FBInkConfig *cfg, FBInkState *state)
{
    (void)cfg; memset(state, 0, sizeof(*state));
}
int fbink_refresh(int fbfd, uint32_t top, uint32_t left, uint32_t width,
                  uint32_t height, const FBInkConfig *cfg)
{
    (void)fbfd; (void)top; (void)left; (void)width; (void)height; (void)cfg;
    return -1;
}
int fbink_print_raw_data(int fbfd, const unsigned char *data, const int w,
                         const int h, const size_t len, short int x_off,
                         short int y_off, const FBInkConfig *cfg)
{
    (void)fbfd; (void)data; (void)w; (void)h; (void)len; (void)x_off;
    (void)y_off; (void)cfg;
    return -1;
}
