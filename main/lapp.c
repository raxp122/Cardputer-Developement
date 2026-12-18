// lapp.c - see lapp.h. The API is documented in docs/apps.md: keep the two in step.
//
// An app is a Lua script that defines some of these functions:
//   draw()            paints the app area (240 x 116 under the status bar)
//   key(k, nav)       a key: k = "a", "enter", "up"..., nav = "up" "down" "left" "right" "ok"
//                     "back" or nil; return true when used (an unused "back" closes the app)
//   update(dt)        app.fps(n) times a second (10 by default), dt = ms since the last call
//   quit()            the app is closing: save what must be kept
// draw() runs after every key() and update(). Errors and endless loops stop the app with a
// message; the memory of the app has a ceiling, so the OS keeps what it needs.
#include "lapp.h"
#include "appfs.h"
#include "board.h"
#include "i18n.h"
#include "ota.h"
#include "settings.h"
#include "ui.h"
#include "wifi_mgr.h"
#include "lauxlib.h"
#include "lua.h"
#include "lualib.h"
#include <dirent.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#include "esp_random.h"
#endif

#define OY        (BAR_H + 1)        // top of the app area
#define APP_H     (SCR_H - OY)
#define FILE_MAX  (64 * 1024)        // fs.read / fs.write
#define SLOW_MS   3000               // a call that takes longer is an endless loop
#define RESERVE   (56 * 1024)        // heap kept for Wi-Fi, TLS and the OS

static lua_State *L;
static app_info_t info;
static char title[32];
static int period = 100;
static uint32_t last_update;
static bool want_exit, awake;
static size_t mem_used, mem_limit;
static uint32_t call_start;
static char err[160];

static const screen_t lapp_screen;

bool lapp_running(void) { return L != NULL; }
bool lapp_awake(void) { return L && awake; }
size_t lapp_mem(void) { return L ? mem_used : 0; }

/* ---------------- memory with a ceiling ---------------- */

static void *l_alloc(void *ud, void *ptr, size_t osize, size_t nsize)
{
    (void)ud;
    size_t old = ptr ? osize : 0;
    if (nsize == 0) {
        free(ptr);
        mem_used -= old;
        return NULL;
    }
    if (mem_used - old + nsize > mem_limit) return NULL;   // Lua collects and tries again
    void *p = realloc(ptr, nsize);
    if (p) mem_used = mem_used - old + nsize;
    return p;
}

static void hook(lua_State *l, lua_Debug *ar)
{
    (void)ar;
    if (board_ms() - call_start > SLOW_MS) luaL_error(l, "%s", T(S_LUA_TIMEOUT));
}

/* ---------------- helpers ---------------- */

static int arg_int(lua_State *l, int i)
{
    lua_Number v = luaL_checknumber(l, i);
    if (!(v > -30000)) return -30000;    // also NaN
    if (v > 30000) return 30000;
    return (int)v;
}

// any value as text (numbers, booleans, nil...), left in place of the argument so that the
// arguments after it keep their index
static const char *arg_str(lua_State *l, int i, size_t *len)
{
    luaL_checkany(l, i);
    luaL_tolstring(l, i, NULL);
    lua_replace(l, i);
    return lua_tolstring(l, i, len);
}

static color_t arg_color(lua_State *l, int i, color_t def)
{
    return (color_t)(luaL_optinteger(l, i, def) & 0xFFFF);
}

static const font_t *arg_font(lua_State *l, int i)
{
    static const char *const names[] = {"s", "m", "b", "l", "xl", NULL};
    static const font_t *const fonts[] = {&font_s, &font_m, &font_b, &font_l, &font_xl};
    return fonts[luaL_checkoption(l, i, "m", names)];
}

/* ---------------- gfx ---------------- */

static int g_rgb(lua_State *l)
{
    int r = arg_int(l, 1), g = arg_int(l, 2), b = arg_int(l, 3);
#define CL(v) ((v) < 0 ? 0 : (v) > 255 ? 255 : (v))
    lua_pushinteger(l, RGB(CL(r), CL(g), CL(b)));
#undef CL
    return 1;
}

static int g_mix(lua_State *l)
{
    lua_pushinteger(l, gfx_mix(arg_color(l, 1, 0), arg_color(l, 2, 0), arg_int(l, 3)));
    return 1;
}

static int g_clear(lua_State *l)
{
    gfx_rect(0, OY, SCR_W, APP_H, arg_color(l, 1, C_BG));
    return 0;
}

static int g_rect(lua_State *l)
{
    gfx_rect(arg_int(l, 1), OY + arg_int(l, 2), arg_int(l, 3), arg_int(l, 4), arg_color(l, 5, C_TEXT));
    return 0;
}

static int g_frame(lua_State *l)
{
    gfx_frame(arg_int(l, 1), OY + arg_int(l, 2), arg_int(l, 3), arg_int(l, 4), arg_color(l, 5, C_TEXT));
    return 0;
}

static int g_rrect(lua_State *l)
{
    int w = arg_int(l, 3), h = arg_int(l, 4), r = arg_int(l, 5);
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    if (w > 0 && h > 0) gfx_rrect(arg_int(l, 1), OY + arg_int(l, 2), w, h, r < 0 ? 0 : r, arg_color(l, 6, C_TEXT));
    return 0;
}

static int g_rframe(lua_State *l)
{
    int w = arg_int(l, 3), h = arg_int(l, 4), r = arg_int(l, 5);
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    if (w > 0 && h > 0) gfx_rframe(arg_int(l, 1), OY + arg_int(l, 2), w, h, r < 0 ? 0 : r, arg_color(l, 6, C_TEXT));
    return 0;
}

static int g_circle(lua_State *l)
{
    int r = arg_int(l, 3);
    if (r > 0 && r < 200) gfx_circle(arg_int(l, 1), OY + arg_int(l, 2), r, arg_color(l, 4, C_TEXT));
    return 0;
}

static int g_pixel(lua_State *l)
{
    gfx_pixel(arg_int(l, 1), OY + arg_int(l, 2), arg_color(l, 3, C_TEXT), 255);
    return 0;
}

static int g_line(lua_State *l)
{
    gfx_line(arg_int(l, 1), OY + arg_int(l, 2), arg_int(l, 3), OY + arg_int(l, 4), arg_color(l, 5, C_TEXT));
    return 0;
}

// the points of a table {x1, y1, x2, y2, ...} -> xy (app coordinates moved to the screen)
static int arg_points(lua_State *l, int i, float *xy)
{
    luaL_checktype(l, i, LUA_TTABLE);
    int n = (int)lua_rawlen(l, i);
    if (n < 4 || n % 2 || n > 2 * GFX_POLY_MAX) luaL_argerror(l, i, "2 to 32 points: {x1, y1, x2, y2, ...}");
    for (int k = 0; k < n; k++) {
        lua_rawgeti(l, i, k + 1);
        lua_Number v = luaL_checknumber(l, -1);
        lua_pop(l, 1);
        if (!(v > -1000)) v = -1000;    // also NaN
        if (v > 1000) v = 1000;
        xy[k] = (float)v + (k % 2 ? OY : 0);
    }
    return n / 2;
}

static int g_poly(lua_State *l)
{
    float xy[2 * GFX_POLY_MAX];
    int n = arg_points(l, 1, xy);
    gfx_poly(xy, n, arg_color(l, 2, C_TEXT));
    return 0;
}

// gfx.polyline(points, color, closed)
static int g_polyline(lua_State *l)
{
    float xy[2 * GFX_POLY_MAX];
    int n = arg_points(l, 1, xy);
    color_t c = arg_color(l, 2, C_TEXT);
    int last = lua_toboolean(l, 3) ? n : n - 1;
    for (int i = 0; i < last; i++) {
        int j = (i + 1) % n;
        gfx_line((int)lroundf(xy[2 * i]), (int)lroundf(xy[2 * i + 1]), (int)lroundf(xy[2 * j]),
                 (int)lroundf(xy[2 * j + 1]), c);
    }
    return 0;
}

// gfx.text(x, y, s, color, font, align): y is the top of the line, align "left" "center" "right"
static int g_text(lua_State *l)
{
    int x = arg_int(l, 1), y = OY + arg_int(l, 2);
    const char *s = arg_str(l, 3, NULL);
    color_t c = arg_color(l, 4, C_TEXT);
    const font_t *f = arg_font(l, 5);
    static const char *const al[] = {"left", "center", "right", NULL};
    int a = luaL_checkoption(l, 6, "left", al);
    int w = gfx_text_w(f, s);
    if (a == 1) x -= w / 2;
    else if (a == 2) x -= w;
    gfx_text(f, x, y, s, c);
    lua_pushinteger(l, x + w);
    return 1;
}

static int g_textw(lua_State *l)
{
    lua_pushinteger(l, gfx_text_w(arg_font(l, 2), arg_str(l, 1, NULL)));
    return 1;
}

static int g_fonth(lua_State *l)
{
    lua_pushinteger(l, arg_font(l, 1)->height);
    return 1;
}

// gfx.box(x, y, w, s, color, font, max_lines): wrapped on spaces, returns the lines drawn
static int g_box(lua_State *l)
{
    int x = arg_int(l, 1), y = OY + arg_int(l, 2), w = arg_int(l, 3);
    const char *s = arg_str(l, 4, NULL);
    int n = gfx_text_box(arg_font(l, 6), x, y, w, (int)luaL_optinteger(l, 7, 20), s, arg_color(l, 5, C_TEXT));
    lua_pushinteger(l, n);
    return 1;
}

static const luaL_Reg GFX[] = {
    {"rgb", g_rgb}, {"mix", g_mix}, {"clear", g_clear}, {"rect", g_rect}, {"frame", g_frame},
    {"rrect", g_rrect}, {"rframe", g_rframe}, {"circle", g_circle}, {"pixel", g_pixel},
    {"line", g_line}, {"poly", g_poly}, {"polyline", g_polyline}, {"text", g_text}, {"textw", g_textw}, {"fonth", g_fonth}, {"box", g_box},
    {NULL, NULL},
};

/* ---------------- app ---------------- */

static int a_exit(lua_State *l) { (void)l; want_exit = true; return 0; }

static int a_fps(lua_State *l)
{
    int f = arg_int(l, 1);
    if (f < 1) f = 1;
    if (f > 30) f = 30;
    period = 1000 / f;
    return 0;
}

static int a_awake(lua_State *l)
{
    awake = lua_toboolean(l, 1);
    return 0;
}

static int a_title(lua_State *l)
{
    snprintf(title, sizeof(title), "%s", arg_str(l, 1, NULL));
    ui_dirty();
    return 0;
}

static int a_toast(lua_State *l)
{
    ui_toast(arg_str(l, 1, NULL));
    return 0;
}

static const luaL_Reg APP[] = {
    {"exit", a_exit}, {"fps", a_fps}, {"title", a_title}, {"toast", a_toast}, {"awake", a_awake},
    {NULL, NULL},
};

/* ---------------- fs: files of the app, in its own folder ---------------- */

static const char *arg_file(lua_State *l, int i, char *path, size_t n)
{
    const char *name = luaL_checkstring(l, i);
    if (!app_file_ok(name)) luaL_argerror(l, i, "file name: letters, digits, . _ - only");
    app_path(path, n, info.id, name);
    return name;
}

static int fail_io(lua_State *l, const char *what)
{
    lua_pushnil(l);
    lua_pushstring(l, what);
    return 2;
}

static int f_read(lua_State *l)
{
    char path[128];
    arg_file(l, 1, path, sizeof(path));
    FILE *f = fopen(path, "rb");
    if (!f) return fail_io(l, "not found");
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (size < 0 || size > FILE_MAX) { fclose(f); return fail_io(l, "too big"); }
    luaL_Buffer b;
    char *p = luaL_buffinitsize(l, &b, (size_t)size);
    size_t r = fread(p, 1, (size_t)size, f);
    fclose(f);
    luaL_pushresultsize(&b, r);
    return 1;
}

static int write_mode(lua_State *l, const char *mode)
{
    char path[128];
    arg_file(l, 1, path, sizeof(path));
    size_t len;
    const char *s = arg_str(l, 2, &len);
    if (len > FILE_MAX) return fail_io(l, "too big");
    FILE *f = fopen(path, mode);
    if (!f) return fail_io(l, "cannot write");
    bool ok = fwrite(s, 1, len, f) == len;
    ok = fclose(f) == 0 && ok;
    if (!ok) return fail_io(l, "cannot write");
    lua_pushboolean(l, 1);
    return 1;
}

static int f_write(lua_State *l) { return write_mode(l, "wb"); }
static int f_append(lua_State *l) { return write_mode(l, "ab"); }

static int f_remove(lua_State *l)
{
    char path[128];
    const char *name = arg_file(l, 1, path, sizeof(path));
    if (!strcmp(name, "main.lua") || !strcmp(name, "app.json")) return fail_io(l, "part of the app");
    lua_pushboolean(l, remove(path) == 0);
    return 1;
}

static int f_exists(lua_State *l)
{
    char path[128];
    arg_file(l, 1, path, sizeof(path));
    FILE *f = fopen(path, "rb");
    if (f) fclose(f);
    lua_pushboolean(l, f != NULL);
    return 1;
}

static int f_list(lua_State *l)
{
    char dir[128];
    app_path(dir, sizeof(dir), info.id, NULL);
    lua_newtable(l);
    DIR *d = opendir(dir);
    if (!d) return 1;
    struct dirent *e;
    int n = 0;
    while ((e = readdir(d)) && n < 200)
        if (app_file_ok(e->d_name)) {
            lua_pushstring(l, e->d_name);
            lua_rawseti(l, -2, ++n);
        }
    closedir(d);
    return 1;
}

static const luaL_Reg FS[] = {
    {"read", f_read}, {"write", f_write}, {"append", f_append}, {"remove", f_remove},
    {"exists", f_exists}, {"list", f_list}, {NULL, NULL},
};

/* ---------------- sys ---------------- */

static int s_millis(lua_State *l) { lua_pushinteger(l, board_ms()); return 1; }

static int s_time(lua_State *l)
{
    time_t now = time(NULL);
    struct tm tm;
    localtime_r(&now, &tm);
    lua_createtable(l, 0, 8);
    lua_pushinteger(l, tm.tm_year + 1900); lua_setfield(l, -2, "year");
    lua_pushinteger(l, tm.tm_mon + 1); lua_setfield(l, -2, "month");
    lua_pushinteger(l, tm.tm_mday); lua_setfield(l, -2, "day");
    lua_pushinteger(l, tm.tm_hour); lua_setfield(l, -2, "hour");
    lua_pushinteger(l, tm.tm_min); lua_setfield(l, -2, "min");
    lua_pushinteger(l, tm.tm_sec); lua_setfield(l, -2, "sec");
    lua_pushinteger(l, tm.tm_wday + 1); lua_setfield(l, -2, "wday");   // 1 = Sunday, as os.date
    lua_pushboolean(l, wifi_mgr_time_synced() || tm.tm_year > 120); lua_setfield(l, -2, "valid");
    return 1;
}

static int s_battery(lua_State *l)
{
    int p = board_battery_pct();
    if (p < 0) lua_pushnil(l);
    else lua_pushinteger(l, p);
    return 1;
}

static int s_wifi(lua_State *l) { lua_pushboolean(l, wifi_mgr_state() == WIFI_CONNECTED); return 1; }
static int s_lang(lua_State *l) { lua_pushstring(l, g_set.lang == LANG_IT ? "it" : "en"); return 1; }
static int s_version(lua_State *l) { lua_pushstring(l, ota_current()); return 1; }
static int s_mem(lua_State *l)
{
    lua_pushinteger(l, (lua_Integer)mem_used);
    lua_pushinteger(l, (lua_Integer)mem_limit);
    return 2;
}

static const luaL_Reg SYS[] = {
    {"millis", s_millis}, {"time", s_time}, {"battery", s_battery}, {"wifi", s_wifi},
    {"lang", s_lang}, {"version", s_version}, {"mem", s_mem}, {NULL, NULL},
};

// print() goes to the serial log
static int l_print(lua_State *l)
{
    int n = lua_gettop(l);
    printf("[%s]", info.id);
    for (int i = 1; i <= n; i++) printf(" %s", luaL_tolstring(l, i, NULL)), lua_pop(l, 1);
    printf("\n");
    return 0;
}

/* ---------------- the state ---------------- */

static bool wifi_paused;   // by this app: on again when it closes

static void close_state(void)
{
    if (L) lua_close(L);
    L = NULL;
    mem_used = 0;
    if (wifi_paused) {
        wifi_paused = false;
        wifi_mgr_pause(false);
    }
}

// the error on top of the stack -> err
static void take_error(int code)
{
    const char *m = lua_tostring(L, -1);
    if (code == LUA_ERRMEM) m = T(S_LUA_NOMEM);
    snprintf(err, sizeof(err), "%s", m ? m : "?");
    printf("[%s] error: %s\n", info.id, err);
    lua_pop(L, 1);
}

static bool call(int nargs, int nres)
{
    call_start = board_ms();
    int r = lua_pcall(L, nargs, nres, 0);
    if (r != LUA_OK) { take_error(r); return false; }
    return true;
}

// pushes the global function name; false (nothing pushed) if the app does not define it
static bool get_fn(const char *name)
{
    if (lua_getglobal(L, name) == LUA_TFUNCTION) return true;
    lua_pop(L, 1);
    return false;
}

// an error: the app closes and the message says why
static void stop_with_error(void)
{
    char t[200];
    snprintf(t, sizeof(t), "%s: %s", T(S_LUA_ERROR), err);
    close_state();                            // first: leave() must not call quit()
    if (ui_top() == &lapp_screen) ui_pop();
    ui_message(info.name, t);
}

typedef struct {
    FILE *f;
    char buf[256];
} reader_t;

static const char *reader(lua_State *l, void *ud, size_t *sz)
{
    (void)l;
    reader_t *r = ud;
    *sz = fread(r->buf, 1, sizeof(r->buf), r->f);
    return *sz ? r->buf : NULL;
}

// require(name): name.lua of the app folder, run once (the result is kept, as in standard Lua)
static int l_require(lua_State *l)
{
    const char *name = luaL_checkstring(l, 1);
    lua_getfield(l, LUA_REGISTRYINDEX, "tessera.loaded");
    if (lua_getfield(l, -1, name) != LUA_TNIL) return 1;
    lua_pop(l, 1);
    char file[48], path[128];
    if (strlen(name) > 36) luaL_argerror(l, 1, "name too long");
    snprintf(file, sizeof(file), "%s.lua", name);
    if (!app_file_ok(file)) luaL_argerror(l, 1, "letters, digits, _ - only");
    app_path(path, sizeof(path), info.id, file);
    reader_t r;
    r.f = fopen(path, "rb");
    if (!r.f) return luaL_error(l, "module '%s' not found (%s)", name, file);
    char chunk[50];
    snprintf(chunk, sizeof(chunk), "@%s", file);
    int code = lua_load(l, reader, &r, chunk, "t");
    fclose(r.f);
    if (code != LUA_OK) return lua_error(l);
    lua_pushstring(l, name);
    lua_call(l, 1, 1);
    if (lua_isnil(l, -1)) { lua_pop(l, 1); lua_pushboolean(l, 1); }
    lua_pushvalue(l, -1);
    lua_setfield(l, -3, name);   // the "tessera.loaded" table
    return 1;
}

static void lib(const char *name, const luaL_Reg *fns)
{
    lua_newtable(L);
    luaL_setfuncs(L, fns, 0);
    lua_setglobal(L, name);
}

static void set_int(const char *name, int v)
{
    lua_pushinteger(L, v);
    lua_setfield(L, -2, name);
}

static bool open_state(void)
{
#ifdef ESP_PLATFORM
    size_t fr = heap_caps_get_free_size(MALLOC_CAP_8BIT);
    uint32_t seed = esp_random();
#else
    size_t fr = 200 * 1024;
    uint32_t seed = 42;   // the same screenshots every time
#endif
    mem_used = 0;
    mem_limit = fr > RESERVE + 24 * 1024 ? fr - RESERVE : 24 * 1024;
    if (mem_limit > 192 * 1024) mem_limit = 192 * 1024;
    L = lua_newstate(l_alloc, NULL);
    if (!L) return false;
    lua_sethook(L, hook, LUA_MASKCOUNT, 1000);

    static const luaL_Reg libs[] = {
        {LUA_GNAME, luaopen_base}, {LUA_COLIBNAME, luaopen_coroutine}, {LUA_TABLIBNAME, luaopen_table},
        {LUA_STRLIBNAME, luaopen_string}, {LUA_MATHLIBNAME, luaopen_math}, {LUA_UTF8LIBNAME, luaopen_utf8},
    };
    for (size_t i = 0; i < sizeof(libs) / sizeof(libs[0]); i++) {
        luaL_requiref(L, libs[i].name, libs[i].func, 1);
        lua_pop(L, 1);
    }
    // no files outside the folder of the app (fs does that), no binary chunks
    lua_pushnil(L); lua_setglobal(L, "dofile");
    lua_pushnil(L); lua_setglobal(L, "loadfile");
    lua_pushcfunction(L, l_print); lua_setglobal(L, "print");
    lua_newtable(L); lua_setfield(L, LUA_REGISTRYINDEX, "tessera.loaded");
    lua_pushcfunction(L, l_require); lua_setglobal(L, "require");
    // load() of text only: a broken binary chunk could crash the interpreter
    if (luaL_dostring(L, "local l = load\n"
                         "load = function(c, n, _, e) if e == nil then return l(c, n, 't') end "
                         "return l(c, n, 't', e) end") != LUA_OK)
        lua_pop(L, 1);
    lua_getglobal(L, "math");
    lua_getfield(L, -1, "randomseed");
    lua_pushinteger(L, seed);
    lua_pcall(L, 1, 0, 0);
    lua_pop(L, 1);

    lib("gfx", GFX);
    lua_getglobal(L, "gfx");
    set_int("W", SCR_W);
    set_int("H", APP_H);
    set_int("BG", C_BG); set_int("PANEL", C_PANEL); set_int("LINE", C_LINE); set_int("TEXT", C_TEXT);
    set_int("DIM", C_DIM); set_int("ACC", C_ACC); set_int("ACC2", C_ACC2); set_int("OK", C_OK);
    set_int("WARN", C_WARN); set_int("ERR", C_ERR);
    lua_pop(L, 1);
    lib("app", APP);
    lua_getglobal(L, "app");
    lua_pushstring(L, info.id); lua_setfield(L, -2, "id");
    lua_pushstring(L, info.name); lua_setfield(L, -2, "name");
    lua_pushstring(L, info.version); lua_setfield(L, -2, "version");
    lua_pop(L, 1);
    lib("fs", FS);
    lib("sys", SYS);
    return true;
}

void lapp_start(const char *id)
{
    if (L) close_state();
    if (!app_info(id, &info)) return;
    snprintf(title, sizeof(title), "%s", info.name);
    period = 100;
    want_exit = awake = false;
    // an app that does not ask for the Wi-Fi gets the RAM of its driver (tens of KB); not in the
    // middle of an update
    ota_state_t os = ota_state();
    if (!info.wifi && os != OTA_CHECKING && os != OTA_DOWNLOADING && !wifi_mgr_paused()) {
        wifi_mgr_pause(true);
        wifi_paused = true;
    }
    if (!open_state()) { snprintf(err, sizeof(err), "%s", T(S_LUA_NOMEM)); stop_with_error(); return; }

    char path[128];
    app_path(path, sizeof(path), id, "main.lua");
    reader_t r;
    r.f = fopen(path, "rb");
    if (!r.f) { snprintf(err, sizeof(err), "%s", T(S_LUA_NO_MAIN)); stop_with_error(); return; }
    call_start = board_ms();
    int code = lua_load(L, reader, &r, "@main.lua", "t");
    fclose(r.f);
    if (code != LUA_OK) { take_error(code); stop_with_error(); return; }
    if (!call(0, 0)) { stop_with_error(); return; }
    if (get_fn("init") && !call(0, 0)) { stop_with_error(); return; }
    if (want_exit) { close_state(); return; }
    last_update = board_ms();
    ui_push(&lapp_screen);
}

/* ---------------- the screen ---------------- */

static void leave(void)
{
    if (!L) return;
    if (get_fn("quit")) call(0, 0);   // an error here only goes to the log
    close_state();
}

static void after_call(void)
{
    if (want_exit) ui_pop();
    else ui_dirty();
}

static void key(const key_ev_t *e)
{
    if (!L) return;
    char k[10];
    key_name(e, k);
    nav_t nav = key_nav(e);
    bool used = false;
    if (get_fn("key")) {
        lua_pushstring(L, k);
        const char *nn = nav_name(nav);
        if (nn) lua_pushstring(L, nn);
        else lua_pushnil(L);
        if (!call(2, 1)) { stop_with_error(); return; }
        used = lua_toboolean(L, -1);
        lua_pop(L, 1);
    }
    if (!used && nav == NAV_BACK && !e->repeat) { ui_pop(); return; }
    after_call();
}

static void frame(uint32_t now)
{
    if (!L || now - last_update < (uint32_t)period) return;
    uint32_t dt = now - last_update;
    last_update = now;
    if (!get_fn("update")) return;
    lua_pushinteger(L, dt);
    if (!call(1, 0)) { stop_with_error(); return; }
    after_call();
}

static void draw(void)
{
    ui_bar(title);
    if (!L) return;
    gfx_clip(0, OY, SCR_W, APP_H);
    bool ok = !get_fn("draw") || call(0, 0);
    gfx_noclip();
    if (!ok) stop_with_error();
}

static const screen_t lapp_screen = {.leave = leave, .key = key, .draw = draw, .frame = frame};
