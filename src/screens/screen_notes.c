#include "../core/app.h"
#include "../core/ui.h"

typedef enum { NM_LIST, NM_EDIT, NM_RENAME, NM_SEARCH, NM_CONFIRM_DEL } NotesMode;

static struct {
    NotesMode mode;
    char names[PP_MAX_NOTES][PP_MAX_NAME];
    int count;
    int sel;
    int scroll;
    char body[PP_MAX_TEXT];
    char path[PP_MAX_PATH];
    char name_buf[PP_MAX_NAME];
    char query[PP_MAX_SEARCH];
    char filtered[PP_MAX_NOTES][PP_MAX_NAME];
    int fcount;
    int fsel;
    bool dirty;
    bool awaiting_vkb;
} S;

static void refresh_list(App *app) {
    storage_list_notes(&app->storage, S.names, PP_MAX_NOTES, &S.count);
    /* simple alpha sort */
    for (int i = 0; i < S.count; i++) {
        for (int j = i + 1; j < S.count; j++) {
            if (strcmp(S.names[j], S.names[i]) < 0) {
                char tmp[PP_MAX_NAME];
                memcpy(tmp, S.names[i], PP_MAX_NAME);
                memcpy(S.names[i], S.names[j], PP_MAX_NAME);
                memcpy(S.names[j], tmp, PP_MAX_NAME);
            }
        }
    }
    if (S.sel >= S.count) S.sel = S.count > 0 ? S.count - 1 : 0;
}

static void apply_filter(void) {
    S.fcount = 0;
    S.fsel = 0;
    for (int i = 0; i < S.count; i++) {
        if (S.query[0] && !strstr(S.names[i], S.query)) continue;
        snprintf(S.filtered[S.fcount++], PP_MAX_NAME, "%s", S.names[i]);
    }
}

static void open_sel(App *app) {
    if (S.count <= 0) return;
    const char *name = S.query[0] ? S.filtered[S.fsel] : S.names[S.sel];
    if (!name || !name[0]) return;
    storage_note_path(&app->storage, name, S.path, sizeof(S.path));
    snprintf(S.name_buf, sizeof(S.name_buf), "%s", name);
    storage_read_file(S.path, S.body, sizeof(S.body));
    S.dirty = false;
    S.mode = NM_EDIT;
}

static void enter(App *app) {
    memset(&S, 0, sizeof(S));
    S.mode = NM_LIST;
    refresh_list(app);
}

static void leave(App *app) {
    if (S.mode == NM_EDIT && S.dirty) storage_write_file(S.path, S.body);
    (void)app;
}

static void finish_vkb(App *app) {
    if (!S.awaiting_vkb) return;
    S.awaiting_vkb = false;
    if (app->vkb.cancelled) {
        app->vkb.cancelled = false;
        if (S.mode == NM_RENAME || S.mode == NM_SEARCH) S.mode = NM_LIST;
        return;
    }
    if (!app->vkb.done) return;
    app->vkb.done = false;

    if (S.mode == NM_EDIT) {
        S.dirty = true;
        storage_write_file(S.path, S.body);
        S.dirty = false;
    } else if (S.mode == NM_RENAME) {
        if (!S.name_buf[0]) { S.mode = NM_LIST; return; }
        if (!strstr(S.name_buf, ".txt")) {
            size_t n = strlen(S.name_buf);
            if (n + 4 < sizeof(S.name_buf)) strcat(S.name_buf, ".txt");
        }
        char newpath[PP_MAX_PATH];
        storage_note_path(&app->storage, S.name_buf, newpath, sizeof(newpath));
        if (S.path[0]) storage_rename_file(S.path, newpath);
        else storage_write_file(newpath, "");
        refresh_list(app);
        S.mode = NM_LIST;
    } else if (S.mode == NM_SEARCH) {
        apply_filter();
        S.mode = NM_LIST;
    }
}

static void update(App *app, Uint32 dt) {
    (void)dt;
    if (app->vkb.active) {
        S.awaiting_vkb = true;
        return;
    }
    finish_vkb(app);

    if (S.mode == NM_CONFIRM_DEL) {
        if (input_pressed(&app->input, PP_KEY_A)) {
            if (S.count > 0) {
                char path[PP_MAX_PATH];
                storage_note_path(&app->storage, S.names[S.sel], path, sizeof(path));
                storage_delete_file(path);
                refresh_list(app);
            }
            S.mode = NM_LIST;
        }
        if (input_pressed(&app->input, PP_KEY_B)) S.mode = NM_LIST;
        return;
    }

    if (S.mode == NM_EDIT) {
        if (input_pressed(&app->input, PP_KEY_B)) {
            if (S.dirty) storage_write_file(S.path, S.body);
            S.mode = NM_LIST;
            refresh_list(app);
            return;
        }
        if (input_pressed(&app->input, PP_KEY_A)) {
            vkb_open(&app->vkb, "EDIT NOTE", S.body, sizeof(S.body));
            S.awaiting_vkb = true;
        }
        return;
    }

    /* LIST */
    int n = S.query[0] ? S.fcount : S.count;
    int *sel = S.query[0] ? &S.fsel : &S.sel;
    if (input_repeat(&app->input, PP_KEY_UP) && n > 0) *sel = ui_clamp(*sel - 1, 0, n - 1);
    if (input_repeat(&app->input, PP_KEY_DOWN) && n > 0) *sel = ui_clamp(*sel + 1, 0, n - 1);
    if (input_pressed(&app->input, PP_KEY_A) && n > 0) open_sel(app);
    if (input_pressed(&app->input, PP_KEY_Y)) {
        S.mode = NM_RENAME;
        snprintf(S.name_buf, sizeof(S.name_buf), "note_%ld.txt", (long)time(NULL));
        S.path[0] = 0;
        vkb_open(&app->vkb, "NEW NOTE NAME", S.name_buf, sizeof(S.name_buf));
        S.awaiting_vkb = true;
    }
    if (input_pressed(&app->input, PP_KEY_X) && S.count > 0) {
        S.mode = NM_RENAME;
        snprintf(S.name_buf, sizeof(S.name_buf), "%s", S.names[S.sel]);
        storage_note_path(&app->storage, S.names[S.sel], S.path, sizeof(S.path));
        vkb_open(&app->vkb, "RENAME NOTE", S.name_buf, sizeof(S.name_buf));
        S.awaiting_vkb = true;
    }
    if (input_pressed(&app->input, PP_KEY_SELECT) && S.count > 0) {
        S.mode = NM_CONFIRM_DEL;
    }
    if (input_pressed(&app->input, PP_KEY_START)) {
        S.mode = NM_SEARCH;
        S.query[0] = 0;
        vkb_open(&app->vkb, "FILTER NOTES", S.query, sizeof(S.query));
        S.awaiting_vkb = true;
    }
}

static void draw(App *app) {
    Gfx *g = &app->gfx;
    ui_draw_chrome(g, "POCKETPIP // NOTES", app->tab, app->status_clock, app_tab_hints(app->tab));
    gfx_panel(g, 24, 50, PP_W - 48, 380);

    if (S.mode == NM_CONFIRM_DEL) {
        gfx_text_centered(g, PP_W / 2, 180, "DELETE NOTE?", g->colors.danger, 2);
        gfx_text_centered(g, PP_W / 2, 220, S.names[S.sel], g->colors.text, 1);
        gfx_text_centered(g, PP_W / 2, 260, "A:CONFIRM  B:CANCEL", g->colors.dim, 1);
        return;
    }

    if (S.mode == NM_EDIT) {
        char head[140];
        snprintf(head, sizeof(head), "%s%s", S.name_buf, S.dirty ? " *" : "");
        gfx_text(g, 40, 64, head, g->colors.accent, 1);
        gfx_text(g, 40, 90, "A:EDIT TEXT  B:BACK", g->colors.dim, 1);
        int y = 120;
        const char *p = S.body;
        char line[76];
        int li = 0, lines = 0;
        if (!p[0]) gfx_text(g, 40, 140, "(empty)", g->colors.dim, 1);
        while (*p && lines < 22) {
            if (*p == '\n' || li >= 70) {
                line[li] = 0;
                gfx_text(g, 40, y, line, g->colors.text, 1);
                y += 12; li = 0; lines++;
                if (*p == '\n') p++;
                continue;
            }
            line[li++] = *p++;
        }
        if (li && lines < 22) { line[li] = 0; gfx_text(g, 40, y, line, g->colors.text, 1); }
        return;
    }

    char info[64];
    snprintf(info, sizeof(info), "%d NOTES%s%s", S.count, S.query[0] ? "  FILTER:" : "", S.query);
    gfx_text(g, 40, 64, info, g->colors.accent, 1);

    int n = S.query[0] ? S.fcount : S.count;
    int sel = S.query[0] ? S.fsel : S.sel;
    if (n == 0) {
        gfx_text(g, 40, 120, "No notes. Press Y to create.", g->colors.dim, 1);
        return;
    }
    int start = sel > 12 ? sel - 12 : 0;
    for (int i = start; i < n && i < start + 18; i++) {
        const char *name = S.query[0] ? S.filtered[i] : S.names[i];
        ui_draw_list_item(g, 40, 96 + (i - start) * 16, PP_W - 100, name, i == sel);
    }
}

void screen_notes_register(ScreenFns *s) {
    s->enter = enter;
    s->leave = leave;
    s->update = update;
    s->draw = draw;
}
