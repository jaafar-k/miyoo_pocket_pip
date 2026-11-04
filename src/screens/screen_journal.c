#include "../core/app.h"
#include "../core/ui.h"
#ifdef _WIN32
#include <windows.h>
#endif

static struct {
    char text[PP_MAX_TEXT];
    char path[PP_MAX_PATH];
    bool dirty;
    bool search_mode;
    char query[PP_MAX_SEARCH];
    char results[32][PP_MAX_NAME];
    int result_count;
    int result_sel;
    int scroll;
} S;

static void load_day(App *app) {
    storage_journal_path(&app->storage, &app->focus_date, S.path, sizeof(S.path));
    if (!storage_read_file(S.path, S.text, sizeof(S.text))) S.text[0] = 0;
    S.dirty = false;
    S.scroll = 0;
}

static void save_day(App *app) {
    if (!S.dirty) return;
    storage_ensure_dirs(&app->storage);
    storage_write_file(S.path, S.text);
    S.dirty = false;
    (void)app;
}

static void shift_day(App *app, int delta) {
    save_day(app);
    long j = date_to_jdn(app->focus_date.y, app->focus_date.m, app->focus_date.d) + delta;
    date_from_jdn(j, &app->focus_date.y, &app->focus_date.m, &app->focus_date.d);
    load_day(app);
}

static void enter(App *app) {
    memset(&S, 0, sizeof(S));
    load_day(app);
}

static void leave(App *app) {
    save_day(app);
}

static void run_search(App *app) {
    S.result_count = 0;
    S.result_sel = 0;
    if (!S.query[0]) return;
#ifdef _WIN32
    char pattern[PP_MAX_PATH];
    snprintf(pattern, sizeof(pattern), "%s\\*.txt", app->storage.journal);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        char path[PP_MAX_PATH], body[PP_MAX_TEXT];
        snprintf(path, sizeof(path), "%s\\%s", app->storage.journal, fd.cFileName);
        if (!storage_read_file(path, body, sizeof(body))) continue;
        if (!strstr(body, S.query) && !strstr(fd.cFileName, S.query)) continue;
        if (S.result_count >= 32) break;
        snprintf(S.results[S.result_count++], PP_MAX_NAME, "%s", fd.cFileName);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
#else
    DIR *d = opendir(app->storage.journal);
    if (!d) return;
    struct dirent *ent;
    while ((ent = readdir(d)) != NULL) {
        size_t len = strlen(ent->d_name);
        if (len < 5 || strcmp(ent->d_name + len - 4, ".txt") != 0) continue;
        char path[PP_MAX_PATH], body[PP_MAX_TEXT];
        snprintf(path, sizeof(path), "%s/%s", app->storage.journal, ent->d_name);
        if (!storage_read_file(path, body, sizeof(body))) continue;
        if (!strstr(body, S.query) && !strstr(ent->d_name, S.query)) continue;
        if (S.result_count >= 32) break;
        snprintf(S.results[S.result_count++], PP_MAX_NAME, "%s", ent->d_name);
    }
    closedir(d);
#endif
}

static void open_result(App *app) {
    if (S.result_count <= 0) return;
    int y, m, d;
    if (sscanf(S.results[S.result_sel], "%d-%d-%d", &y, &m, &d) == 3) {
        save_day(app);
        app->focus_date.y = y; app->focus_date.m = m; app->focus_date.d = d;
        load_day(app);
        S.search_mode = false;
    }
}

static void update(App *app, Uint32 dt) {
    (void)dt;
    /* Reload when calendar (or another tab) changes focus date */
    {
        char expect[PP_MAX_PATH];
        storage_journal_path(&app->storage, &app->focus_date, expect, sizeof(expect));
        if (strcmp(expect, S.path) != 0) {
            save_day(app);
            load_day(app);
        }
    }
    /* Detect VKB completion */
    static bool was_vkb = false;
    if (app->vkb.active) {
        was_vkb = true;
        return;
    }
    if (was_vkb) {
        was_vkb = false;
        if (app->vkb.done) {
            if (S.search_mode) {
                run_search(app);
            } else {
                S.dirty = true;
                save_day(app);
            }
        } else if (app->vkb.cancelled && !S.search_mode) {
            load_day(app); /* revert */
        }
        app->vkb.done = false;
        app->vkb.cancelled = false;
    }

    if (S.search_mode && S.result_count > 0) {
        if (input_repeat(&app->input, PP_KEY_UP)) S.result_sel = ui_clamp(S.result_sel - 1, 0, S.result_count - 1);
        if (input_repeat(&app->input, PP_KEY_DOWN)) S.result_sel = ui_clamp(S.result_sel + 1, 0, S.result_count - 1);
        if (input_pressed(&app->input, PP_KEY_A)) open_result(app);
        if (input_pressed(&app->input, PP_KEY_B)) S.search_mode = false;
        return;
    }

    if (input_pressed(&app->input, PP_KEY_LEFT)) shift_day(app, -1);
    if (input_pressed(&app->input, PP_KEY_RIGHT)) shift_day(app, 1);
    if (input_pressed(&app->input, PP_KEY_Y)) {
        save_day(app);
        app->focus_date = date_today();
        load_day(app);
    }
    if (input_pressed(&app->input, PP_KEY_A)) {
        app->vkb.done = false;
        app->vkb.cancelled = false;
        vkb_open(&app->vkb, "JOURNAL ENTRY", S.text, sizeof(S.text));
        was_vkb = true;
    }
    if (input_pressed(&app->input, PP_KEY_X)) {
        S.search_mode = true;
        S.query[0] = 0;
        S.result_count = 0;
        app->vkb.done = false;
        app->vkb.cancelled = false;
        vkb_open(&app->vkb, "SEARCH JOURNAL", S.query, sizeof(S.query));
        was_vkb = true;
    }
    if (input_repeat(&app->input, PP_KEY_UP)) S.scroll = ui_clamp(S.scroll - 1, 0, 200);
    if (input_repeat(&app->input, PP_KEY_DOWN)) S.scroll++;
}

static void draw(App *app) {
    Gfx *g = &app->gfx;
    char title[64];
    snprintf(title, sizeof(title), "POCKETPIP // JOURNAL");
    ui_draw_chrome(g, title, app->tab, app->status_clock, app_tab_hints(app->tab));

    gfx_panel(g, 24, 50, PP_W - 48, 380);
    char head[80];
    int hy, hm, hd;
    gregorian_to_hijri(app->focus_date.y, app->focus_date.m, app->focus_date.d,
                       app->settings.hijri_offset, &hy, &hm, &hd);
    snprintf(head, sizeof(head), "%04d-%02d-%02d  |  %s %02d %04d AH%s",
             app->focus_date.y, app->focus_date.m, app->focus_date.d,
             date_hijri_month_name(hm), hd, hy, S.dirty ? " *" : "");
    gfx_text(g, 40, 64, head, g->colors.accent, 1);

    if (S.search_mode) {
        gfx_text(g, 40, 90, "SEARCH RESULTS", g->colors.dim, 1);
        if (S.result_count == 0) {
            gfx_text(g, 40, 120, S.query[0] ? "No matches." : "Enter a query.", g->colors.text, 1);
        } else {
            for (int i = 0; i < S.result_count && i < 18; i++) {
                ui_draw_list_item(g, 40, 110 + i * 16, PP_W - 100, S.results[i], i == S.result_sel);
            }
        }
        return;
    }

    /* word-wrap-ish line display */
    int y = 90 - S.scroll * 12;
    const char *p = S.text;
    char line[76];
    int li = 0;
    int drawn = 0;
    if (!p[0]) {
        gfx_text(g, 40, 120, "(empty — press A to write)", g->colors.dim, 1);
        return;
    }
    while (*p && drawn < 40) {
        if (*p == '\n' || li >= 70) {
            line[li] = 0;
            if (y >= 90 && y < 400) {
                gfx_text(g, 40, y, line, g->colors.text, 1);
                drawn++;
            }
            y += 12;
            li = 0;
            if (*p == '\n') p++;
            continue;
        }
        line[li++] = *p++;
    }
    if (li > 0 && drawn < 40) {
        line[li] = 0;
        if (y >= 90 && y < 400) gfx_text(g, 40, y, line, g->colors.text, 1);
    }
}

void screen_journal_register(ScreenFns *s) {
    s->enter = enter;
    s->leave = leave;
    s->update = update;
    s->draw = draw;
}
