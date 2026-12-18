// gfx.c - see gfx.h
#include "gfx.h"
#include "core.h"
#include <math.h>
#include <string.h>

uint16_t *gfx_fb;
static int cx0, cy0, cx1 = SCR_W, cy1 = SCR_H;   // clip box, end exclusive

static inline uint16_t swap16(uint16_t v) { return (uint16_t)((v >> 8) | (v << 8)); }

void gfx_init(uint16_t *fb) { gfx_fb = fb; gfx_noclip(); }

void gfx_clip(int x, int y, int w, int h)
{
    cx0 = x < 0 ? 0 : x;
    cy0 = y < 0 ? 0 : y;
    cx1 = x + w > SCR_W ? SCR_W : x + w;
    cy1 = y + h > SCR_H ? SCR_H : y + h;
}

void gfx_noclip(void) { cx0 = cy0 = 0; cx1 = SCR_W; cy1 = SCR_H; }

color_t gfx_mix(color_t a, color_t b, int al)
{
    if (al <= 0) return a;
    if (al >= 255) return b;
    int ra = a >> 11, ga = (a >> 5) & 63, ba = a & 31;
    int rb = b >> 11, gb = (b >> 5) & 63, bb = b & 31;
    int r = ra + ((rb - ra) * al + 127) / 255;
    int g = ga + ((gb - ga) * al + 127) / 255;
    int bl = ba + ((bb - ba) * al + 127) / 255;
    return (color_t)((r << 11) | (g << 5) | bl);
}

void gfx_pixel(int x, int y, color_t c, int al)
{
    if (x < cx0 || y < cy0 || x >= cx1 || y >= cy1 || al <= 0) return;
    uint16_t *p = &gfx_fb[y * SCR_W + x];
    *p = swap16(al >= 255 ? c : gfx_mix(swap16(*p), c, al));
}

void gfx_rect(int x, int y, int w, int h, color_t c)
{
    int x0 = x < cx0 ? cx0 : x, y0 = y < cy0 ? cy0 : y;
    int x1 = x + w > cx1 ? cx1 : x + w, y1 = y + h > cy1 ? cy1 : y + h;
    if (x0 >= x1 || y0 >= y1) return;
    uint16_t v = swap16(c);
    for (int yy = y0; yy < y1; yy++) {
        uint16_t *p = &gfx_fb[yy * SCR_W + x0];
        for (int xx = x0; xx < x1; xx++) *p++ = v;
    }
}

void gfx_fill(color_t c)
{
    int a = cx0, b = cy0, e = cx1, f = cy1;
    gfx_noclip();
    gfx_rect(0, 0, SCR_W, SCR_H, c);
    cx0 = a; cy0 = b; cx1 = e; cy1 = f;
}

void gfx_hline(int x, int y, int w, color_t c) { gfx_rect(x, y, w, 1, c); }
void gfx_vline(int x, int y, int h, color_t c) { gfx_rect(x, y, 1, h, c); }

void gfx_frame(int x, int y, int w, int h, color_t c)
{
    gfx_hline(x, y, w, c);
    gfx_hline(x, y + h - 1, w, c);
    gfx_vline(x, y, h, c);
    gfx_vline(x + w - 1, y, h, c);
}

// coverage of pixel (px, py) by a disc of radius r centred at (cx, cy), 0-255
static int disc_cov(float px, float py, float cx, float cy, float r)
{
    float d = sqrtf((px - cx) * (px - cx) + (py - cy) * (py - cy));
    float a = r - d + 0.5f;
    if (a <= 0) return 0;
    if (a >= 1) return 255;
    return (int)(a * 255);
}

void gfx_rrect(int x, int y, int w, int h, int r, color_t c)
{
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    if (r <= 0) { gfx_rect(x, y, w, h, c); return; }
    gfx_rect(x, y + r, w, h - 2 * r, c);
    gfx_rect(x + r, y, w - 2 * r, r, c);
    gfx_rect(x + r, y + h - r, w - 2 * r, r, c);
    float fr = (float)r;
    for (int j = 0; j < r; j++)
        for (int i = 0; i < r; i++) {
            int a = disc_cov(i + 0.5f, j + 0.5f, fr, fr, fr);
            if (!a) continue;
            gfx_pixel(x + i, y + j, c, a);
            gfx_pixel(x + w - 1 - i, y + j, c, a);
            gfx_pixel(x + i, y + h - 1 - j, c, a);
            gfx_pixel(x + w - 1 - i, y + h - 1 - j, c, a);
        }
}

void gfx_rframe(int x, int y, int w, int h, int r, color_t c)
{
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    gfx_hline(x + r, y, w - 2 * r, c);
    gfx_hline(x + r, y + h - 1, w - 2 * r, c);
    gfx_vline(x, y + r, h - 2 * r, c);
    gfx_vline(x + w - 1, y + r, h - 2 * r, c);
    float fr = (float)r;
    for (int j = 0; j < r; j++)
        for (int i = 0; i < r; i++) {
            int out = disc_cov(i + 0.5f, j + 0.5f, fr, fr, fr);
            int in = disc_cov(i + 0.5f, j + 0.5f, fr, fr, fr - 1);
            int a = out - in;
            if (a <= 0) continue;
            gfx_pixel(x + i, y + j, c, a);
            gfx_pixel(x + w - 1 - i, y + j, c, a);
            gfx_pixel(x + i, y + h - 1 - j, c, a);
            gfx_pixel(x + w - 1 - i, y + h - 1 - j, c, a);
        }
}

void gfx_circle(int cx, int cy, int r, color_t c)
{
    for (int y = -r - 1; y <= r; y++)
        for (int x = -r - 1; x <= r; x++) {
            int a = disc_cov(x + 0.5f, y + 0.5f, 0, 0, (float)r);
            if (a) gfx_pixel(cx + x, cy + y, c, a);
        }
}

static void blit_a4(const uint8_t *a4, int w, int h, int x, int y, color_t c)
{
    for (int j = 0; j < h; j++) {
        int yy = y + j;
        if (yy < cy0 || yy >= cy1) continue;
        for (int i = 0; i < w; i++) {
            int n = j * w + i;
            int v = (a4[n >> 1] >> ((n & 1) ? 0 : 4)) & 15;
            if (v) gfx_pixel(x + i, yy, c, v * 17);
        }
    }
}

void gfx_icon(const icon_t *ic, int x, int y, color_t c) { blit_a4(ic->a4, ic->w, ic->h, x, y, c); }

void gfx_line(int x0, int y0, int x1, int y1, color_t c)
{
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
    int dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1;
    int e = dx + dy;
    for (int n = 0; n < 2000; n++) {
        gfx_pixel(x0, y0, c, 255);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * e;
        if (e2 >= dy) { e += dy; x0 += sx; }
        if (e2 <= dx) { e += dx; y0 += sy; }
    }
}

// even-odd scanlines, 4 sub-rows per pixel row and exact coverage along x
void gfx_poly(const float *xy, int n, color_t c)
{
    if (n < 3 || n > GFX_POLY_MAX) return;
    float minx = xy[0], maxx = xy[0], miny = xy[1], maxy = xy[1];
    for (int i = 1; i < n; i++) {
        float x = xy[2 * i], y = xy[2 * i + 1];
        if (x < minx) minx = x;
        if (x > maxx) maxx = x;
        if (y < miny) miny = y;
        if (y > maxy) maxy = y;
    }
    int x0 = minx < cx0 ? cx0 : (int)minx, x1 = maxx >= cx1 ? cx1 - 1 : (int)maxx;
    int y0 = miny < cy0 ? cy0 : (int)miny, y1 = maxy >= cy1 ? cy1 - 1 : (int)maxy;
    if (x0 > x1 || y0 > y1) return;
    static float cov[SCR_W + 1];
    for (int y = y0; y <= y1; y++) {
        for (int x = x0; x <= x1 + 1; x++) cov[x] = 0;
        for (int s = 0; s < 4; s++) {
            float sy = y + (s + 0.5f) / 4;
            float xs[GFX_POLY_MAX];
            int k = 0;
            for (int i = 0; i < n; i++) {
                int j = (i + 1) % n;
                float ax = xy[2 * i], ay = xy[2 * i + 1], bx = xy[2 * j], by = xy[2 * j + 1];
                if ((ay <= sy && by > sy) || (by <= sy && ay > sy)) xs[k++] = ax + (sy - ay) * (bx - ax) / (by - ay);
            }
            for (int i = 1; i < k; i++)
                for (int m = i; m > 0 && xs[m] < xs[m - 1]; m--) { float t = xs[m]; xs[m] = xs[m - 1]; xs[m - 1] = t; }
            for (int p = 0; p + 1 < k; p += 2) {
                float xa = xs[p] < x0 ? x0 : xs[p], xb = xs[p + 1] > x1 + 1 ? x1 + 1 : xs[p + 1];
                if (xb <= xa) continue;
                int ia = (int)xa, ib = (int)xb;
                if (ia == ib) {
                    cov[ia] += (xb - xa) * 0.25f;
                } else {
                    cov[ia] += (ia + 1 - xa) * 0.25f;
                    for (int x = ia + 1; x < ib; x++) cov[x] += 0.25f;
                    cov[ib] += (xb - ib) * 0.25f;   // ib <= x1 + 1 <= SCR_W
                }
            }
        }
        for (int x = x0; x <= x1; x++) {
            int a = (int)(cov[x] * 255 + 0.5f);
            if (a > 0) gfx_pixel(x, y, c, a > 255 ? 255 : a);
        }
    }
}

static const glyph_t *glyph(const font_t *f, uint32_t cp)
{
    if (cp == 0x2026) return NULL;   // "…" is drawn as three dots (not in Latin-1)
    if (cp < f->first || cp >= (uint32_t)f->first + f->count) cp = '?';
    const glyph_t *g = &f->glyphs[cp - f->first];
    if (!g->adv) g = &f->glyphs['?' - f->first];
    return g;
}

static int ellipsis_w(const font_t *f) { return f->glyphs['.' - f->first].adv * 3; }

static int draw_cp(const font_t *f, int x, int y, uint32_t cp, color_t c)
{
    const glyph_t *g = glyph(f, cp);
    if (!g) {
        for (int i = 0; i < 3; i++) x = draw_cp(f, x, y, '.', c);
        return x;
    }
    if (g->w && x + g->x < cx1 && x + g->x + g->w > cx0)
        blit_a4(f->bmp + g->off, g->w, g->h, x + g->x, y + g->y, c);
    return x + g->adv;
}

int gfx_text(const font_t *f, int x, int y, const char *s, color_t c)
{
    while (s && *s) x = draw_cp(f, x, y, utf8_next(&s), c);
    return x;
}

int gfx_text_w(const font_t *f, const char *s)
{
    int w = 0;
    while (s && *s) {
        const glyph_t *g = glyph(f, utf8_next(&s));
        w += g ? g->adv : ellipsis_w(f);
    }
    return w;
}

void gfx_text_center(const font_t *f, int cx, int y, const char *s, color_t c)
{
    gfx_text(f, cx - gfx_text_w(f, s) / 2, y, s, c);
}

void gfx_text_right(const font_t *f, int rx, int y, const char *s, color_t c)
{
    gfx_text(f, rx - gfx_text_w(f, s), y, s, c);
}

int gfx_text_fit(const font_t *f, int x, int y, int maxw, const char *s, color_t c)
{
    if (gfx_text_w(f, s) <= maxw) return gfx_text(f, x, y, s, c);
    int limit = maxw - ellipsis_w(f), w = 0;
    while (s && *s) {
        const char *p = s;
        uint32_t cp = utf8_next(&p);
        const glyph_t *g = glyph(f, cp);
        int a = g ? g->adv : ellipsis_w(f);
        if (w + a > limit) break;
        x = draw_cp(f, x, y, cp, c);
        w += a;
        s = p;
    }
    for (int i = 0; i < 3; i++) x = draw_cp(f, x, y, '.', c);
    return x;
}

int gfx_text_box(const font_t *f, int x, int y, int w, int max_lines, const char *s, color_t c)
{
    int lines = 0;
    char buf[160];
    while (s && *s && lines < max_lines) {
        // longest run of words that fits; a word too long for a line is cut
        const char *p = s, *brk = NULL;
        int width = 0;
        while (*p && *p != '\n') {
            const char *q = p;
            uint32_t cp = utf8_next(&q);
            const glyph_t *g = glyph(f, cp);
            int a = g ? g->adv : ellipsis_w(f);
            if (width + a > w) break;
            width += a;
            p = q;
            if (*p == ' ' || *p == 0 || *p == '\n') brk = p;
        }
        const char *end = (*p == 0 || *p == '\n') ? p : (brk ? brk : p);
        if (end == s) end = p > s ? p : s + 1;
        size_t n = (size_t)(end - s);
        if (n >= sizeof(buf)) n = sizeof(buf) - 1;
        memcpy(buf, s, n);
        buf[n] = 0;
        if (lines == max_lines - 1 && *end && *end != '\n')
            gfx_text_fit(f, x, y, w, s, c);   // last line: the rest, cut
        else
            gfx_text(f, x, y, buf, c);
        lines++;
        y += f->height;
        s = end;
        while (*s == ' ') s++;
        if (*s == '\n') s++;
    }
    return lines;
}
