#ifndef FONT_H
#define FONT_H
#include <stdint.h>
void draw_text(
    uint32_t *fb, int fbw, int fbh, int x, int y, const char *s, uint32_t color, int scale);
int text_width(const char *s, int scale);
void draw_text_compact(uint32_t *fb, int fbw, int fbh, int x, int y, const char *s, uint32_t color);
int text_width_compact(const char *s);
#endif
