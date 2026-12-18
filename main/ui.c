// ui.c - see ui.h
#include "ui.h"
#include "board.h"
#include "i18n.h"
#include "wifi_mgr.h"
#include <stdio.h>
#include <string.h>
#include <time.h>

#define STACK_MAX 8
static const screen_t *stack[STACK_MAX];
static int depth;
static bool dirty = true;

static char toast_msg[96];
static int toast_ticks;                 // 100 ms ticks left
static char async_msg[96];
static volatile int async_pending;

// what the status bar showed: drawn again when it changes
static int bar_min = -1, bar_bat = -1, bar_wifi = -1;

void ui_dirty(void) { dirty = true; }
const screen_t *ui_top(void) { return depth ? stack[depth - 1] : NULL; }

void ui_init(const screen_t *root)
{
    depth = 0;
    ui_push(root);
}

void ui_push(const screen_t *s)
{
    if (depth >= STACK_MAX) return;
    stack[depth++] = s;
    if (s->enter) s->enter();
    dirty = true;
}

void ui_pop(void)
{
    if (depth <= 1) return;
    const screen_t *s = stack[--depth];
    if (s->leave) s->leave();
    const screen_t *t = stack[depth - 1];
    if (t->resume) t->resume();
    dirty = true;
}

void ui_home(void)
{
    while (depth > 1) ui_pop();
}

void ui_key(const key_ev_t *e)
{
    if (toast_ticks && !e->repeat) { toast_ticks = 0; dirty = true; }
    const screen_t *s = ui_top();
    if (e->code == K_HOME && !e->repeat && depth > 1) {   // the G0 button: home from anywhere
        ui_home();
        return;
    }
    if (s && s->key) s->key(e);
}

void ui_tick(void)
{
    if (__atomic_load_n(&async_pending, __ATOMIC_ACQUIRE)) {
        ui_toast(async_msg);
        __atomic_store_n(&async_pending, 0, __ATOMIC_RELEASE);
    }
    if (toast_ticks && --toast_ticks == 0) dirty = true;
    const screen_t *s = ui_top();
    if (s && s->tick) s->tick();
    // status bar contents
    time_t now = time(NULL);
    struct tm tm;
    localtime_r(&now, &tm);
    int m = tm.tm_hour * 60 + tm.tm_min;
    int b = board_battery_pct();
    int w = wifi_mgr_state() == WIFI_CONNECTED ? rssi_bars(wifi_mgr_rssi()) + 1 : 0;
    if (m != bar_min || b != bar_bat || w != bar_wifi) dirty = true;
}

void ui_frame(uint32_t now)
{
    const screen_t *s = ui_top();
    if (s && s->frame) s->frame(now);
}

bool ui_needs_draw(void) { return dirty; }

void ui_toast(const char *msg)
{
    snprintf(toast_msg, sizeof(toast_msg), "%s", msg);
    toast_ticks = 25;
    dirty = true;
}

void ui_toast_async(const char *msg)
{
    if (__atomic_load_n(&async_pending, __ATOMIC_ACQUIRE)) return;
    snprintf(async_msg, sizeof(async_msg), "%s", msg);
    __atomic_store_n(&async_pending, 1, __ATOMIC_RELEASE);
}

void ui_draw(void)
{
    dirty = false;
    const screen_t *s = ui_top();
    if (s && s->draw) s->draw();
    if (toast_ticks) {
        const font_t *f = &font_m;
        int w = gfx_text_w(f, toast_msg) + 20;
        if (w > SCR_W - 16) { f = &font_s; w = gfx_text_w(f, toast_msg) + 20; }
        if (w > SCR_W - 16) w = SCR_W - 16;
        int x = (SCR_W - w) / 2, y = SCR_H - 34;
        gfx_rrect(x, y, w, 24, 8, C_TEXT);
        gfx_text_fit(f, x + 10, y + 12 - f->height / 2, w - 20, toast_msg, C_BG);
    }
}

/* ---------------- drawing helpers ---------------- */

void ui_battery(int x, int y, int pct, color_t c)
{
    gfx_rframe(x, y, 16, 9, 2, c);
    gfx_rect(x + 16, y + 3, 2, 3, c);
    int w = pct < 0 ? 0 : (pct * 12 + 50) / 100;
    color_t f = pct >= 0 && pct <= 15 ? C_ERR : c;
    if (w > 0) gfx_rect(x + 2, y + 2, w, 5, f);
}

void ui_wifi_bars(int x, int y, int bars, color_t c)
{
    for (int i = 0; i < 4; i++) {
        int h = 3 + i * 2;
        gfx_rect(x + i * 3, y + 9 - h, 2, h, i < bars ? c : C_LINE);
    }
}

void ui_bar(const char *title)
{
    gfx_fill(C_BG);
    time_t now = time(NULL);
    struct tm tm;
    localtime_r(&now, &tm);
    bar_min = tm.tm_hour * 60 + tm.tm_min;
    bar_bat = board_battery_pct();
    wifi_state_t ws = wifi_mgr_state();
    bar_wifi = ws == WIFI_CONNECTED ? rssi_bars(wifi_mgr_rssi()) + 1 : 0;

    int x = SCR_W - 4;
    // battery
    x -= 18;
    ui_battery(x, 5, bar_bat, C_TEXT);
    char t[8];
    snprintf(t, sizeof(t), "%d%%", bar_bat < 0 ? 0 : bar_bat);
    x -= 3;
    if (bar_bat >= 0) {
        gfx_text_right(&font_s, x, 3, t, C_DIM);
        x -= gfx_text_w(&font_s, t) + 6;
    }
    // Wi-Fi
    if (ws != WIFI_OFF) {
        x -= 11;
        ui_wifi_bars(x, 4, ws == WIFI_CONNECTED ? bar_wifi - 1 : 0,
                     ws == WIFI_CONNECTED ? C_TEXT : C_DIM);
        x -= 6;
    }
    // time (only once it is known)
    if (wifi_mgr_time_synced() || tm.tm_year > 120) {
        snprintf(t, sizeof(t), "%02d:%02d", tm.tm_hour, tm.tm_min);
        gfx_text_right(&font_b, x, 2, t, C_TEXT);
        x -= gfx_text_w(&font_b, t) + 6;
    }
    if (title) gfx_text_fit(&font_b, 6, 2, x - 6, title, C_ACC);
    gfx_hline(0, BAR_H, SCR_W, C_PANEL);
}

void ui_hint(const char *text)
{
    gfx_rect(0, HINT_Y - 1, SCR_W, SCR_H - HINT_Y + 1, C_BG);
    gfx_text_fit(&font_s, 6, HINT_Y, SCR_W - 12, text, C_DIM);
}

void ui_progress(int x, int y, int w, int h, int pct, color_t c)
{
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    gfx_rrect(x, y, w, h, h / 2, C_PANEL);
    int f = w * pct / 100;
    if (f >= h) gfx_rrect(x, y, f, h, h / 2, c);
    else if (f > 0) gfx_rrect(x, y, h, h, h / 2, c);
}

/* ---------------- list ---------------- */

void list_init(list_t *l, int n, int y, int h, int row_h)
{
    l->n = n;
    l->sel = 0;
    l->top = 0;
    l->y = y;
    l->h = h;
    l->row_h = row_h;
}

void list_set_n(list_t *l, int n)
{
    l->n = n;
    if (l->sel >= n) l->sel = n ? n - 1 : 0;
    if (l->top > l->sel) l->top = l->sel;
}

bool list_nav(list_t *l, nav_t nav)
{
    if (!l->n) return false;
    int old = l->sel;
    int page = l->h / l->row_h;
    if (nav == NAV_UP) l->sel = l->sel > 0 ? l->sel - 1 : l->n - 1;
    else if (nav == NAV_DOWN) l->sel = l->sel < l->n - 1 ? l->sel + 1 : 0;
    else if (nav == NAV_LEFT) l->sel = l->sel - page < 0 ? 0 : l->sel - page;
    else if (nav == NAV_RIGHT) l->sel = l->sel + page >= l->n ? l->n - 1 : l->sel + page;
    return l->sel != old;
}

void ui_row_bg(int y, int h, bool sel)
{
    if (!sel) return;
    gfx_rrect(3, y, SCR_W - 10, h, 5, gfx_mix(C_BG, C_ACC, 60));
    gfx_rect(3, y + 3, 2, h - 6, C_ACC);
}

void list_draw(list_t *l, void (*row)(int i, int y, bool sel))
{
    int vis = l->h / l->row_h;
    if (l->sel < l->top) l->top = l->sel;
    if (l->sel >= l->top + vis) l->top = l->sel - vis + 1;
    if (l->top > l->n - vis) l->top = l->n - vis > 0 ? l->n - vis : 0;
    gfx_clip(0, l->y, SCR_W, l->h);
    for (int i = l->top; i < l->n && i < l->top + vis; i++) {
        int y = l->y + (i - l->top) * l->row_h;
        ui_row_bg(y, l->row_h - 1, i == l->sel);
        row(i, y, i == l->sel);
    }
    gfx_noclip();
    if (l->n > vis) {   // scroll bar
        int th = l->h * vis / l->n;
        if (th < 8) th = 8;
        int ty = l->y + (l->h - th) * l->top / (l->n - vis);
        gfx_rect(SCR_W - 3, l->y, 2, l->h, C_PANEL);
        gfx_rect(SCR_W - 3, ty, 2, th, C_DIM);
    }
}

/* ---------------- text input ---------------- */

static struct {
    char title[40];
    char text[96];
    int maxlen;
    bool secret, show;
    void (*done)(const char *);
} in;

static void in_draw(void)
{
    ui_bar(in.title);
    int y = 40;
    gfx_rrect(6, y, SCR_W - 12, 26, 6, C_PANEL);
    gfx_rframe(6, y, SCR_W - 12, 26, 6, C_ACC);
    char shown[100];
    const char *s = in.text;
    if (in.secret && !in.show) {
        size_t n = 0;
        for (const char *p = in.text; *p && n < sizeof(shown) - 1; utf8_next(&p)) shown[n++] = '*';
        shown[n] = 0;
        s = shown;
    }
    // the end of the text stays visible
    int maxw = SCR_W - 34, w = gfx_text_w(&font_m, s);
    while (w > maxw && *s) {
        utf8_next(&s);
        w = gfx_text_w(&font_m, s);
    }
    int x = gfx_text(&font_m, 13, y + 6, s, C_TEXT);
    gfx_rect(x + 1, y + 6, 2, 14, C_ACC);   // cursor
    char cnt[24];
    snprintf(cnt, sizeof(cnt), "%d/%d", (int)strlen(in.text), in.maxlen);
    gfx_text_right(&font_s, SCR_W - 8, y + 30, cnt, C_DIM);
    if (in.secret)
        gfx_text(&font_s, 8, y + 30, in.show ? T(S_INPUT_HIDE) : T(S_INPUT_SHOW), C_DIM);
    ui_hint(T(S_HINT_INPUT));
}

static void in_key(const key_ev_t *e)
{
    size_t n = strlen(in.text);
    switch (e->code) {
    case K_CHAR:
        if ((int)n < in.maxlen && n + 1 < sizeof(in.text)) {
            in.text[n] = e->ch;
            in.text[n + 1] = 0;
        }
        break;
    case K_BACKSPACE:
        if (n) utf8_pop(in.text);
        else if (!e->repeat) { void (*d)(const char *) = in.done; ui_pop(); if (d) d(NULL); return; }
        break;
    case K_DELETE:
        in.text[0] = 0;
        break;
    case K_TAB:
        in.show = !in.show;
        break;
    case K_ESC: {
        void (*d)(const char *) = in.done;
        ui_pop();
        if (d) d(NULL);
        return;
    }
    case K_ENTER: {
        char copy[96];
        snprintf(copy, sizeof(copy), "%s", in.text);
        void (*d)(const char *) = in.done;
        ui_pop();
        if (d) d(copy);
        return;
    }
    default:
        return;
    }
    ui_dirty();
}

static const screen_t input_screen = {.key = in_key, .draw = in_draw};

void ui_input(const char *title, const char *initial, int maxlen, bool secret,
              void (*done)(const char *text))
{
    snprintf(in.title, sizeof(in.title), "%s", title);
    snprintf(in.text, sizeof(in.text), "%s", initial ? initial : "");
    in.maxlen = maxlen < (int)sizeof(in.text) - 1 ? maxlen : (int)sizeof(in.text) - 1;
    in.secret = secret;
    in.show = false;
    in.done = done;
    ui_push(&input_screen);
}

/* ---------------- confirm / message ---------------- */

static struct {
    char title[40];
    char text[160];
    bool yes_sel;
    void (*yes)(void);
} dlg;

static const screen_t *dlg_under(void) { return depth >= 2 ? stack[depth - 2] : NULL; }

static void dlg_box(void)
{
    // the screen below stays visible, dimmed by the box over it
    const screen_t *u = dlg_under();
    if (u && u->draw) u->draw();
    gfx_rrect(14, 26, SCR_W - 28, SCR_H - 40, 10, C_PANEL);
    gfx_rframe(14, 26, SCR_W - 28, SCR_H - 40, 10, C_LINE);
}

static void confirm_draw(void)
{
    dlg_box();
    gfx_text_box(&font_m, 26, 36, SCR_W - 52, 3, dlg.text, C_TEXT);
    const char *no = T(S_NO), *yes = T(S_YES);
    int bw = 70, y = SCR_H - 42;
    int xn = SCR_W / 2 - bw - 6, xy = SCR_W / 2 + 6;
    gfx_rrect(xn, y, bw, 20, 6, !dlg.yes_sel ? C_ACC : C_BG);
    gfx_text_center(&font_b, xn + bw / 2, y + 3, no, !dlg.yes_sel ? C_BG : C_TEXT);
    gfx_rrect(xy, y, bw, 20, 6, dlg.yes_sel ? C_ACC : C_BG);
    gfx_text_center(&font_b, xy + bw / 2, y + 3, yes, dlg.yes_sel ? C_BG : C_TEXT);
}

static void confirm_key(const key_ev_t *e)
{
    nav_t n = key_nav(e);
    if (e->code == K_CHAR && (e->ch == 'y' || e->ch == 's')) n = NAV_OK, dlg.yes_sel = true;
    if (e->code == K_CHAR && e->ch == 'n') n = NAV_BACK;
    if (n == NAV_LEFT || n == NAV_RIGHT || e->code == K_TAB) { dlg.yes_sel = !dlg.yes_sel; ui_dirty(); }
    else if (n == NAV_BACK) ui_pop();
    else if (n == NAV_OK) {
        void (*y)(void) = dlg.yes_sel ? dlg.yes : NULL;
        ui_pop();
        if (y) y();
    }
}

static const screen_t confirm_screen = {.key = confirm_key, .draw = confirm_draw};

void ui_confirm(const char *question, void (*yes)(void))
{
    snprintf(dlg.text, sizeof(dlg.text), "%s", question);
    dlg.yes = yes;
    dlg.yes_sel = false;
    ui_push(&confirm_screen);
}

static void msg_draw(void)
{
    dlg_box();
    gfx_text_fit(&font_b, 26, 34, SCR_W - 52, dlg.title, C_ACC);
    gfx_text_box(&font_m, 26, 52, SCR_W - 52, 4, dlg.text, C_TEXT);
}

static void msg_key(const key_ev_t *e)
{
    if (!e->repeat) ui_pop();
}

static const screen_t message_screen = {.key = msg_key, .draw = msg_draw};

void ui_message(const char *title, const char *text)
{
    snprintf(dlg.title, sizeof(dlg.title), "%s", title);
    snprintf(dlg.text, sizeof(dlg.text), "%s", text);
    ui_push(&message_screen);
}
