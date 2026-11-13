/*
 * screen_journal.c — One plain-text entry per Gregorian day.
 *
 * Which day? app->focus_date (shared with CAL). File path is derived:
 *   data/journal/YYYY-MM-DD.txt
 *
 * Naming:
 *   text / path / dirty / scroll — the open entry
 *   search_mode  — X: substring search across all journal files
 *   browse_mode  — SELECT: pick from days that already have content
 *   results[]    — filenames (or day labels) shown in those list modes
 *   result_sel   — highlight in that list
 */
#include "../core/app.h"
#include "../core/ui.h"
#ifdef _WIN32
#include <windows.h>
#endif

enum { JR_MAX = 128 }; /* max search/browse hits kept in memory */

static struct {
    char text[PP_MAX_TEXT];
    char path[PP_MAX_PATH];
    bool dirty;
    bool search_mode;
    bool browse_mode;
    char query[PP_MAX_SEARCH];
    char results[JR_MAX][PP_MAX_NAME];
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
    app_flash_status(app, "SAVED");
}

/* Save → bump date via Julian day → reload (prev/next day without data loss). */
static void shift_day(App *app, int delta) {
    save_day(app);
    long j = date_to_jdn(app->focus_date.y, app->focus_date.m, app->focus_date.d) + delta;
    date_from_jdn(j, &app->focus_date.y, &app->focus_date.m, &app->focus_date.d);
    load_day(app);
}

static bool text_has_content(const char *s) {
    if (!s) return false;
    for (; *s; s++) {
        if (!isspace((unsigned char)*s)) return true;
    }
    return false;
}

static int cmp_entry_name(const void *a, const void *b) {
    return strcmp((const char *)a, (const char *)b);
}

/* Prefer selecting the entry matching focus_date (or nearest older). */
static void select_near_focus(App *app) {
    char want[PP_MAX_NAME];
    snprintf(want, sizeof(want), "%04d-%02d-%02d.txt",
             app->focus_date.y, app->focus_date.m, app->focus_date.d);
    S.result_sel = 0;
    for (int i = 0; i < S.result_count; i++) {
        int c = strcmp(S.results[i], want);
        if (c == 0) { S.result_sel = i; return; }
        if (c < 0) S.result_sel = i;
        else return;
    }
}

static void enter(App *app) {
    memset(&S, 0, sizeof(S));
    load_day(app); /* uses app->focus_date (possibly set by CAL) */
}

static void leave(App *app) {
    save_day(app); /* auto-save on tab leave — no explicit Save button */
}

/* Scan journal/\*.txt for query in filename or body (simple full-text search). */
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
        if (S.result_count >= JR_MAX) break;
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
        if (S.result_count >= JR_MAX) break;
        snprintf(S.results[S.result_count++], PP_MAX_NAME, "%s", ent->d_name);
    }
    closedir(d);
#endif
    if (S.result_count > 1)
        qsort(S.results, (size_t)S.result_count, PP_MAX_NAME, cmp_entry_name);
}

/* All non-empty journal days, oldest → newest. */
static void run_browse(App *app) {
    S.result_count = 0;
    S.result_sel = 0;
#ifdef _WIN32
    char pattern[PP_MAX_PATH];
    snprintf(pattern, sizeof(pattern), "%s\\*.txt", app->storage.journal);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        size_t len = strlen(fd.cFileName);
        if (len < 5 || strcmp(fd.cFileName + len - 4, ".txt") != 0) continue;
        char path[PP_MAX_PATH], body[PP_MAX_TEXT];
        snprintf(path, sizeof(path), "%s\\%s", app->storage.journal, fd.cFileName);
        if (!storage_read_file(path, body, sizeof(body))) continue;
        if (!text_has_content(body)) continue;
        if (S.result_count >= JR_MAX) break;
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
        if (!text_has_content(body)) continue;
        if (S.result_count >= JR_MAX) break;
        snprintf(S.results[S.result_count++], PP_MAX_NAME, "%s", ent->d_name);
    }
    closedir(d);
#endif
    if (S.result_count > 1)
        qsort(S.results, (size_t)S.result_count, PP_MAX_NAME, cmp_entry_name);
    select_near_focus(app);
}

static void open_result(App *app) {
    if (S.result_count <= 0) return;
    int y, m, d;
    if (sscanf(S.results[S.result_sel], "%d-%d-%d", &y, &m, &d) == 3) {
        save_day(app);
        app->focus_date.y = y; app->focus_date.m = m; app->focus_date.d = d;
        load_day(app);
        S.search_mode = false;
        S.browse_mode = false;
    }
}

static void update(App *app, Uint32 dt) {
    (void)dt;
    /* Hot-reload if Calendar (or another tab) changed focus_date under us. */
    {
        char expect[PP_MAX_PATH];
        storage_journal_path(&app->storage, &app->focus_date, expect, sizeof(expect));
        if (strcmp(expect, S.path) != 0) {
            save_day(app);
            load_day(app);
        }
    }
    /* VKB edge-detect: while active, yield; on close, commit or revert.
     * was_vkb is static so it survives across frames (closure-like). */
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
            load_day(app); /* cancel → discard VKB buffer, reload from disk */
        }
        app->vkb.done = false;
        app->vkb.cancelled = false;
    }

    /* Search / browse list sub-modes eat D-pad / A / B before day navigation. */
    if ((S.search_mode || S.browse_mode) && !app->vkb.active) {
        if (S.result_count > 0) {
            if (input_repeat(&app->input, PP_KEY_UP))
                S.result_sel = ui_clamp(S.result_sel - 1, 0, S.result_count - 1);
            if (input_repeat(&app->input, PP_KEY_DOWN))
                S.result_sel = ui_clamp(S.result_sel + 1, 0, S.result_count - 1);
            if (input_pressed(&app->input, PP_KEY_A)) open_result(app);
        }
        if (input_pressed(&app->input, PP_KEY_B) ||
            (S.browse_mode && input_pressed(&app->input, PP_KEY_SELECT))) {
            S.search_mode = false;
            S.browse_mode = false;
        }
        return;
    }

    if (input_pressed(&app->input, PP_KEY_LEFT)) shift_day(app, -1);
    if (input_pressed(&app->input, PP_KEY_RIGHT)) shift_day(app, 1);
    if (input_pressed(&app->input, PP_KEY_Y)) {
        save_day(app);
        app->focus_date = date_today();
        load_day(app);
    }
    /* A: edit body via VKB (writes into S.text in place). */
    if (input_pressed(&app->input, PP_KEY_A)) {
        app->vkb.done = false;
        app->vkb.cancelled = false;
        vkb_open_body(&app->vkb, "JOURNAL ENTRY", S.text, sizeof(S.text));
        was_vkb = true;
    }
    /* X: search query VKB, then run_search on done. */
    if (input_pressed(&app->input, PP_KEY_X)) {
        S.search_mode = true;
        S.browse_mode = false;
        S.query[0] = 0;
        S.result_count = 0;
        app->vkb.done = false;
        app->vkb.cancelled = false;
        vkb_open(&app->vkb, "SEARCH JOURNAL", S.query, sizeof(S.query));
        was_vkb = true;
    }
    /* SELECT: browse only days that have non-empty entries. */
    if (input_pressed(&app->input, PP_KEY_SELECT)) {
        save_day(app);
        S.search_mode = false;
        S.browse_mode = true;
        run_browse(app);
    }
    if (input_repeat(&app->input, PP_KEY_UP)) S.scroll = ui_clamp(S.scroll - 1, 0, 500);
    if (input_repeat(&app->input, PP_KEY_DOWN)) S.scroll = ui_clamp(S.scroll + 1, 0, 500);
    /* B closes overlay and returns to CAL. */
    if (input_pressed(&app->input, PP_KEY_B)) {
        leave(app);
        app->journal_open = false;
        app->tab = TAB_CAL;
    }
}

static void draw(App *app) {
    Gfx *g = &app->gfx;
    int lh = gfx_line_h(g);
    char title[64];
    snprintf(title, sizeof(title), "POCKETPIP // JOURNAL");
    ui_draw_chrome(g, title, TAB_CAL, app->status_clock,
                   "A:EDIT  X:SEARCH  SELECT:ENTRIES  Y:TODAY  L/R:DAY  B:BACK");

    const int px = 24, py = UI_CONTENT_Y, pw = PP_W - 48, ph = UI_CONTENT_H;
    gfx_panel(g, px, py, pw, ph);
    int cx = px + 8, cy = py + 8, cw = pw - 16, ch = ph - 16;

    int wd = date_weekday(app->focus_date.y, app->focus_date.m, app->focus_date.d);
    char head[96];
    if (app->settings.hijri_enabled) {
        /* Greg (+ weekday) left; Arabic day + Hijri right — same row. */
        snprintf(head, sizeof(head), "%s %04d-%02d-%02d%s",
                 date_weekday_name(wd),
                 app->focus_date.y, app->focus_date.m, app->focus_date.d,
                 S.dirty ? " *" : "");
        gfx_text(g, cx, cy, head, g->colors.accent, 1);

        int hy, hm, hd, ar = app->settings.hijri_arabic;
        char hdate[96], hpart[128];
        settings_gregorian_to_hijri(&app->settings, app->focus_date.y, app->focus_date.m, app->focus_date.d,
                                   &hy, &hm, &hd);
        date_format_hijri(hdate, sizeof(hdate), hy, hm, hd, ar);
        snprintf(hpart, sizeof(hpart), "%s %s", date_weekday_name_lang(wd, ar), hdate);

        /* Previous smaller Hijri font size. */
        int saved = g->font_scale, sen = g->en_px, sar = g->ar_px;
        int hen = sen > 8 ? sen - 4 : sen;
        int har = sar > 16 ? sar - 6 : sar;
        if (hen < 6) hen = 6;
        if (har < 12) har = 12;
        gfx_set_fonts(g, 4, hen, har);
        int hlh = gfx_line_h(g);
        int hy_pos = cy + (lh - hlh) / 2;
        int vw = gfx_text_w(g, hpart, 1);
        int box_x = cx + cw - vw;
        if (box_x < cx) box_x = cx;
        gfx_text_line(g, box_x, hy_pos, cx + cw - box_x, hpart, g->colors.dim, 1);
        gfx_set_fonts(g, saved, sen, sar);
    } else {
        snprintf(head, sizeof(head), "%s %04d-%02d-%02d%s",
                 date_weekday_name(wd),
                 app->focus_date.y, app->focus_date.m, app->focus_date.d,
                 S.dirty ? " *" : "");
        gfx_text(g, cx, cy, head, g->colors.accent, 1);
    }

    int body_top = cy + lh + 6;
    int body_h = cy + ch - body_top;
    /* Shrink body so text stays above the VKB overlay (not under it). */
    bool editing = app->vkb.active && !app->vkb.preview && app->vkb.target == S.text;
    if (editing) {
        int top = vkb_top(g, &app->vkb);
        if (top - 4 < body_top + body_h) body_h = top - 4 - body_top;
    }
    if (body_h < lh) body_h = lh;

    if (S.search_mode || S.browse_mode) {
        gfx_clip_set(g, cx, body_top, cw, body_h);
        const char *label = S.browse_mode ? "ENTRIES" : "SEARCH RESULTS";
        gfx_text(g, cx, body_top, label, g->colors.dim, 1);
        if (S.result_count == 0) {
            const char *empty = S.browse_mode
                ? "No journal entries yet."
                : (S.query[0] ? "No matches." : "Enter a query.");
            gfx_text(g, cx, body_top + lh + 4, empty, g->colors.text, 1);
        } else {
            char meta[32];
            snprintf(meta, sizeof(meta), "%d", S.result_count);
            int mw = gfx_text_w(g, meta, 1);
            gfx_text(g, cx + cw - mw, body_top, meta, g->colors.dim, 1);

            int list_top = body_top + lh + 4;
            int list_h = body_h - (lh + 4);
            int vis = list_h / lh;
            if (vis < 1) vis = 1;
            int start = S.result_sel - vis + 1;
            if (start < 0) start = 0;
            for (int i = start; i < S.result_count && i < start + vis; i++) {
                /* Strip .txt for a cleaner date label. */
                char label_line[PP_MAX_NAME];
                snprintf(label_line, sizeof(label_line), "%s", S.results[i]);
                size_t n = strlen(label_line);
                if (n > 4 && strcmp(label_line + n - 4, ".txt") == 0)
                    label_line[n - 4] = 0;
                ui_draw_list_item(g, cx, list_top + (i - start) * lh, cw - 8,
                                  label_line, i == S.result_sel);
            }
        }
        gfx_clip_clear(g);
        return;
    }

    if (!S.text[0] && !editing) {
        gfx_text(g, cx, body_top + 8, "(empty — press A to write)", g->colors.dim, 1);
        return;
    }

    ui_draw_text_body(g, cx, body_top, cw, body_h, S.text,
                      editing ? (int)app->vkb.cursor : -1, &S.scroll);
}

void screen_journal_register(ScreenFns *s) {
    s->enter = enter;
    s->leave = leave;
    s->update = update;
    s->draw = draw;
} /* register into app screen table */
