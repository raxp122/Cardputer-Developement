// gfx.h - drawing into one RGB565 framebuffer (240x135, 64.8 KB of internal RAM) that
// display.c sends to the panel. Pure C: the simulator (tools/sim) uses it as it is.
// Pixels are stored byte-swapped (the order the ST7789 reads them); the API takes plain RGB565.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define SCR_W 240
#define SCR_H 135

typedef uint16_t color_t;
#define RGB(r, g, b) ((color_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))

typedef struct {
    uint16_t off;          // first byte in the bitmap
    uint8_t  w, h;
    int8_t   x, y;         // from the pen: right, down from the top of the line
    uint8_t  adv;
} glyph_t;

typedef struct {
    uint8_t  height;       // line height
    uint8_t  ascent;
    uint16_t first, count; // code points first .. first + count - 1
    const glyph_t *glyphs;
    const uint8_t *bmp;    // 4 bpp alpha
} font_t;

typedef struct {
    uint8_t w, h;
    const uint8_t *a4;     // 4 bpp alpha, rows not padded
} icon_t;

extern const font_t font_s, font_m, font_b, font_l, font_xl;
extern const icon_t icon_apps, icon_wifi, icon_update, icon_gear, icon_info, icon_keys, icon_folder,
    icon_grove, icon_search;
extern const icon_t icon_apps_s, icon_wifi_s, icon_update_s, icon_gear_s, icon_info_s,
    icon_keys_s, icon_folder_s, icon_grove_s, icon_store_s, icon_search_s, icon_lock_xs;

extern uint16_t *gfx_fb;

void gfx_init(uint16_t *fb);
void gfx_clip(int x, int y, int w, int h);    // drawing limited to this box
void gfx_noclip(void);

color_t gfx_mix(color_t a, color_t b, int alpha);   // alpha 0 = a, 255 = b
void gfx_fill(color_t c);
void gfx_pixel(int x, int y, color_t c, int alpha);
void gfx_rect(int x, int y, int w, int h, color_t c);
void gfx_frame(int x, int y, int w, int h, color_t c);
void gfx_rrect(int x, int y, int w, int h, int r, color_t c);        // filled, smooth corners
void gfx_rframe(int x, int y, int w, int h, int r, color_t c);       // 1 px outline
void gfx_circle(int cx, int cy, int r, color_t c);                   // filled
void gfx_hline(int x, int y, int w, color_t c);
void gfx_vline(int x, int y, int h, color_t c);
void gfx_icon(const icon_t *ic, int x, int y, color_t c);
// filled polygon with smooth edges; xy = x0, y0, x1, y1... (sub-pixel), at most GFX_POLY_MAX points
#define GFX_POLY_MAX 32
void gfx_poly(const float *xy, int n, color_t c);
void gfx_line(int x0, int y0, int x1, int y1, color_t c);   // 1 px

// text: y is the top of the line. Return the x after the text.
int  gfx_text(const font_t *f, int x, int y, const char *s, color_t c);
int  gfx_text_w(const font_t *f, const char *s);
void gfx_text_center(const font_t *f, int cx, int y, const char *s, color_t c);
void gfx_text_right(const font_t *f, int rx, int y, const char *s, color_t c);
// cut with "…" to fit in maxw pixels
int  gfx_text_fit(const font_t *f, int x, int y, int maxw, const char *s, color_t c);
// wrapped on spaces inside a box; returns the number of lines drawn
int  gfx_text_box(const font_t *f, int x, int y, int w, int max_lines, const char *s, color_t c);
