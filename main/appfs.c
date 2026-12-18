// appfs.c - see appfs.h
#include "appfs.h"
#include "i18n.h"
#include "sd.h"
#include "settings.h"
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

void app_path(char *out, size_t n, const char *id, const char *name)
{
    if (name) snprintf(out, n, "%s/%s/%s", SD_APPS, id, name);
    else snprintf(out, n, "%s/%s", SD_APPS, id);
}

static bool is_dir(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

bool app_info(const char *id, app_info_t *a)
{
    char path[128], buf[768];
    memset(a, 0, sizeof(*a));
    snprintf(a->id, sizeof(a->id), "%s", id);
    snprintf(a->name, sizeof(a->name), "%s", id);
    app_path(path, sizeof(path), id, NULL);
    if (!is_dir(path)) return false;
    app_path(path, sizeof(path), id, "app.json");
    FILE *f = fopen(path, "r");
    if (!f) return true;
    size_t r = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    buf[r] = 0;
    bool it = g_set.lang == LANG_IT;
    if (!(it && json_get_str(buf, "name_it", a->name, sizeof(a->name))))
        json_get_str(buf, "name", a->name, sizeof(a->name));
    if (!(it && json_get_str(buf, "description_it", a->desc, sizeof(a->desc))))
        json_get_str(buf, "description", a->desc, sizeof(a->desc));
    json_get_str(buf, "version", a->version, sizeof(a->version));
    a->wifi = json_get_bool(buf, "wifi", false);
    return true;
}

int app_count(void)
{
    if (!sd_mount()) return -1;
    DIR *d = opendir(SD_APPS);
    if (!d) return 0;
    int n = 0;
    char path[128];
    struct dirent *e;
    while ((e = readdir(d)))
        if (app_id_ok(e->d_name)) {
            app_path(path, sizeof(path), e->d_name, NULL);
            if (is_dir(path)) n++;
        }
    closedir(d);
    return n;
}

int app_list(app_info_t *out, int max)
{
    if (!sd_mount()) return -1;
    DIR *d = opendir(SD_APPS);
    if (!d) return 0;
    int n = 0;
    struct dirent *e;
    while ((e = readdir(d)) && n < max) {
        if (!app_id_ok(e->d_name)) continue;   // also skips "." and the hidden folders
        if (app_info(e->d_name, &out[n])) n++;
    }
    closedir(d);
    for (int i = 1; i < n; i++)
        for (int k = i; k > 0 && strcasecmp(out[k].name, out[k - 1].name) < 0; k--) {
            app_info_t t = out[k]; out[k] = out[k - 1]; out[k - 1] = t;
        }
    return n;
}

/* ---------------- packages ---------------- */

typedef struct {
    FILE *in, *out;
    const char *id;
} unpack_t;

static int u_read(void *c, void *buf, int n) { return (int)fread(buf, 1, n, ((unpack_t *)c)->in); }

static bool u_begin(void *c, const char *name, uint32_t size)
{
    (void)size;
    unpack_t *u = c;
    char path[128];
    app_path(path, sizeof(path), u->id, name);
    u->out = fopen(path, "wb");
    return u->out != NULL;
}

static bool u_data(void *c, const void *buf, int n)
{
    unpack_t *u = c;
    return fwrite(buf, 1, n, u->out) == (size_t)n;
}

static bool u_end(void *c)
{
    unpack_t *u = c;
    bool ok = fclose(u->out) == 0;
    u->out = NULL;
    return ok;
}

static int generation;
int app_generation(void) { return generation; }

int app_install(const char *path, const char *id)
{
    generation++;
    if (!app_id_ok(id)) return TPK_ERR_NAME;
    unpack_t u = {.id = id};
    u.in = fopen(path, "rb");
    if (!u.in) return TPK_ERR_FORMAT;
    // first only the check, so that a broken package leaves the installed app as it was
    tpk_io_t io = {u_read, NULL, NULL, NULL, &u};
    int r = tpk_unpack(&io);
    if (r > 0) {
        char dir[128];
        mkdir(SD_DIR, 0775);
        mkdir(SD_APPS, 0775);
        app_path(dir, sizeof(dir), id, NULL);
        mkdir(dir, 0775);
        if (!is_dir(dir)) r = TPK_ERR_WRITE;
    } else if (r == 0) {
        r = TPK_ERR_FORMAT;   // a package with no files
    }
    if (r > 0) {
        rewind(u.in);
        io = (tpk_io_t){u_read, u_begin, u_data, u_end, &u};
        r = tpk_unpack(&io);
        if (u.out) fclose(u.out);
    }
    fclose(u.in);
    return r;
}

bool app_remove(const char *id)
{
    generation++;
    if (!app_id_ok(id)) return false;
    char dir[128], path[300];
    app_path(dir, sizeof(dir), id, NULL);
    DIR *d = opendir(dir);
    if (d) {
        struct dirent *e;
        while ((e = readdir(d))) {
            if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
            snprintf(path, sizeof(path), "%s/%s", dir, e->d_name);
            remove(path);
        }
        closedir(d);
    }
    return rmdir(dir) == 0 || !is_dir(dir);
}

/* ---------------- catalogue ---------------- */

int store_read(store_item_t *items, int max)
{
    FILE *f = fopen(STORE_FILE, "r");
    if (!f) return -1;
    char line[400];
    int n = 0;
    while (n < max && fgets(line, sizeof(line), f))
        if (store_parse_line(line, &items[n])) n++;
    fclose(f);
    return n;
}

const char *store_name(const store_item_t *it)
{
    return g_set.lang == LANG_IT && it->name_it[0] ? it->name_it : it->name;
}

const char *store_desc(const store_item_t *it)
{
    return g_set.lang == LANG_IT && it->desc_it[0] ? it->desc_it : it->desc;
}
