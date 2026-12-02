#ifndef TERM_FONT_H
#define TERM_FONT_H
#include <stdint.h>
#define TERM_FONT_CELL_W 10
#define TERM_FONT_CELL_H 17
#define TERM_FONT_LINE_H 18
void term_draw_text(uint32_t *fb, int fbw, int fbh, int x, int y, const char *s, uint32_t color);
int term_text_width(const char *s);
#endif
