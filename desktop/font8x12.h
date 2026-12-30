#ifndef DIT_FONT8X12_H
#define DIT_FONT8X12_H

#include <stdint.h>

#define DIT_FONT_W 8
#define DIT_FONT_H 12

void dit_fb_fill_rect(uint8_t *fb, int32_t fbw, int32_t fbh,
                      int32_t x, int32_t y, int32_t w, int32_t h, int32_t rgb);
void dit_fb_draw_border(uint8_t *fb, int32_t fbw, int32_t fbh,
                        int32_t x, int32_t y, int32_t w, int32_t h, int32_t rgb);
void dit_fb_draw_char(uint8_t *fb, int32_t fbw, int32_t fbh,
                      int32_t x, int32_t y, char ch, int32_t rgb);
void dit_fb_draw_text(uint8_t *fb, int32_t fbw, int32_t fbh,
                      int32_t x, int32_t y, const char *text, int32_t rgb);
void dit_fb_draw_text_max(uint8_t *fb, int32_t fbw, int32_t fbh,
                          int32_t x, int32_t y, const char *text, int32_t max_chars, int32_t rgb);

#endif /* DIT_FONT8X12_H */
