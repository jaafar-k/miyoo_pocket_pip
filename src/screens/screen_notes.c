#include "../core/app.h"
#include "../core/ui.h"
#include "../core/utf8.h"

typedef enum {
    NM_LIST,
    NM_EDIT,
    NM_RENAME,
    NM_SEARCH,
    NM_CONFIRM_DEL,
    NM_SET_GROUP,
    NM_NEW_GROUP
} NotesMode;

/* filter_idx: 0=ALL, 1=PINNED, 2..=group, last=UNGROUPED */
static struct {
    NotesMode mode;
    NoteInfo notes[PP_MAX_NOTES];
    int count;
    int view[PP_MAX_NOTES];
    int vcount;
    int sel;
    char body[PP_MAX_TEXT];
    char path[PP_MAX_PATH];
    char name_buf[PP_MAX_NAME];
    char query[PP_MAX_SEARCH];
    char group_buf[PP_MAX_GROUP_NAME];
    char groups[PP_MAX_GROUPS][PP_MAX_GROUP_NAME];
    int gcount;
    int filter_idx; /* into filter ring: ALL/PINNED/groups/UNGROUPED */
    int filter_count;
    int group_sel;
    int edit_scroll;
    bool dirty;
    bool awaiting_vkb;
    bool creating; /* rename mode used for new note */
} S;

static NoteInfo *sel_note(void) {
    if (S.sel < 0 || S.sel >= S.vcount) return NULL;
    int i = S.view[S.sel];
    if (i < 0 || i >= S.count) return NULL;
    return &S.notes[i];
}

static void rebuild_groups(void) {
    S.gcount = 0;
    for (int i = 0; i < S.count; i++) {
        if (!S.notes[i].group[0]) continue;
        int found = 0;
        for (int g = 0; g < S.gcount; g++) {
            if (strcmp(S.groups[g], S.notes[i].group) == 0) { found = 1; break; }
        }
        if (found || S.gcount >= PP_MAX_GROUPS) continue;
        snprintf(S.groups[S.gcount++], PP_MAX_GROUP_NAME, "%s", S.notes[i].group);
    }
    for (int i = 0; i < S.gcount; i++) {
        for (int j = i + 1; j < S.gcount; j++) {
            if (strcmp(S.groups[j], S.groups[i]) < 0) {
                char tmp[PP_MAX_GROUP_NAME];
                memcpy(tmp, S.groups[i], PP_MAX_GROUP_NAME);
                memcpy(S.groups[i], S.groups[j], PP_MAX_GROUP_NAME);
                memcpy(S.groups[j], tmp, PP_MAX_GROUP_NAME);
            }
        }
    }
    /* ALL + PINNED + groups + UNGROUPED */
    S.filter_count = 2 + S.gcount + 1;
    if (S.filter_idx >= S.filter_count) S.filter_idx = 0;
}

static int note_matches_filter(const NoteInfo *n) {
    if (S.filter_idx == 0) return 1; /* ALL */
    if (S.filter_idx == 1) return n->pinned; /* PINNED */
    int ug = S.filter_count - 1;
    if (S.filter_idx == ug) return n->group[0] == 0; /* UNGROUPED */
    int gi = S.filter_idx - 2;
    if (gi < 0 || gi >= S.gcount) return 1;
    return strcmp(n->group, S.groups[gi]) == 0;
}

static void filter_label(char *out, size_t n) {
    if (S.filter_idx == 0) { snprintf(out, n, "ALL"); return; }
    if (S.filter_idx == 1) { snprintf(out, n, "PINNED"); return; }
    if (S.filter_idx == S.filter_count - 1) { snprintf(out, n, "UNGROUPED"); return; }
    int gi = S.filter_idx - 2;
    if (gi >= 0 && gi < S.gcount) snprintf(out, n, "%s", S.groups[gi]);
    else snprintf(out, n, "ALL");
}

static void rebuild_view(void) {
    S.vcount = 0;
    for (int i = 0; i < S.count; i++) {
        if (!note_matches_filter(&S.notes[i])) continue;
        if (S.query[0] && !strstr(S.notes[i].name, S.query)) continue;
        S.view[S.vcount++] = i;
    }
    if (S.sel >= S.vcount) S.sel = S.vcount > 0 ? S.vcount - 1 : 0;
}

static void select_by_name(const char *name) {
    if (!name || !name[0]) return;
    for (int i = 0; i < S.vcount; i++) {
        if (strcmp(S.notes[S.view[i]].name, name) == 0) { S.sel = i; return; }
    }
}

static void refresh_list(App *app) {
    char keep[PP_MAX_NAME] = {0};
    NoteInfo *cur = sel_note();
    if (cur) snprintf(keep, sizeof(keep), "%s", cur->name);
    storage_list_notes_info(&app->storage, S.notes, PP_MAX_NOTES, &S.count);
    rebuild_groups();
    rebuild_view();
    select_by_name(keep);
}

static void open_sel(App *app) {
    NoteInfo *n = sel_note();
    if (!n) return;
    storage_note_path(&app->storage, n->name, S.path, sizeof(S.path));
    snprintf(S.name_buf, sizeof(S.name_buf), "%s", n->name);
    storage_read_file(S.path, S.body, sizeof(S.body));
    S.dirty = false;
    S.edit_scroll = 0;
    S.mode = NM_EDIT;
}

static void toggle_pin(App *app) {
    NoteInfo *n = sel_note();
    if (!n) return;
    int next = n->pinned ? 0 : 1;
    storage_notes_set_pin(&app->storage, n->name, next);
    refresh_list(app);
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
        if (S.mode == NM_RENAME || S.mode == NM_SEARCH || S.mode == NM_NEW_GROUP)
            S.mode = (S.mode == NM_NEW_GROUP) ? NM_SET_GROUP : NM_LIST;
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
        if (S.creating) {
            storage_write_file(newpath, "");
        } else if (S.path[0]) {
            const char *base = strrchr(S.path, PATH_SEP);
            base = base ? base + 1 : S.path;
            char oldname[PP_MAX_NAME];
            snprintf(oldname, sizeof(oldname), "%s", base);
            storage_rename_file(S.path, newpath);
            storage_notes_rename_meta(&app->storage, oldname, S.name_buf);
        }
        S.creating = false;
        refresh_list(app);
        S.mode = NM_LIST;
    } else if (S.mode == NM_SEARCH) {
        rebuild_view();
        S.mode = NM_LIST;
    } else if (S.mode == NM_NEW_GROUP) {
        NoteInfo *n = sel_note();
        if (n) {
            storage_notes_set_group(&app->storage, n->name, S.group_buf);
            refresh_list(app);
        }
        S.mode = NM_LIST;
    }
}

static void update_set_group(App *app) {
    /* entries: (none) + groups + NEW... */
    int n = 1 + S.gcount + 1;
    if (input_repeat(&app->input, PP_KEY_UP))
        S.group_sel = ui_clamp(S.group_sel - 1, 0, n - 1);
    if (input_repeat(&app->input, PP_KEY_DOWN))
        S.group_sel = ui_clamp(S.group_sel + 1, 0, n - 1);
    if (input_pressed(&app->input, PP_KEY_B)) {
        S.mode = NM_LIST;
        return;
    }
    if (!input_pressed(&app->input, PP_KEY_A)) return;

    NoteInfo *note = sel_note();
    if (!note) { S.mode = NM_LIST; return; }

    if (S.group_sel == 0) {
        storage_notes_set_group(&app->storage, note->name, "");
        refresh_list(app);
        S.mode = NM_LIST;
    } else if (S.group_sel == n - 1) {
        S.group_buf[0] = 0;
        S.mode = NM_NEW_GROUP;
        vkb_open(&app->vkb, "GROUP NAME", S.group_buf, sizeof(S.group_buf));
        S.awaiting_vkb = true;
    } else {
        int gi = S.group_sel - 1;
        storage_notes_set_group(&app->storage, note->name, S.groups[gi]);
        refresh_list(app);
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

    if (S.mode == NM_SET_GROUP) {
        update_set_group(app);
        return;
    }

    if (S.mode == NM_CONFIRM_DEL) {
        if (input_pressed(&app->input, PP_KEY_A)) {
            NoteInfo *n = sel_note();
            if (n) {
                char path[PP_MAX_PATH];
                storage_note_path(&app->storage, n->name, path, sizeof(path));
                storage_delete_file(path);
                storage_notes_delete_meta(&app->storage, n->name);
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
            S.edit_scroll = 0;
            refresh_list(app);
            return;
        }
        if (input_pressed(&app->input, PP_KEY_A)) {
            vkb_open(&app->vkb, "EDIT NOTE", S.body, sizeof(S.body));
            S.awaiting_vkb = true;
        }
        if (input_repeat(&app->input, PP_KEY_UP))
            S.edit_scroll = ui_clamp(S.edit_scroll - 1, 0, 500);
        if (input_repeat(&app->input, PP_KEY_DOWN))
            S.edit_scroll = ui_clamp(S.edit_scroll + 1, 0, 500);
        return;
    }

    /* LIST */
    if (input_repeat(&app->input, PP_KEY_UP) && S.vcount > 0)
        S.sel = ui_clamp(S.sel - 1, 0, S.vcount - 1);
    if (input_repeat(&app->input, PP_KEY_DOWN) && S.vcount > 0)
        S.sel = ui_clamp(S.sel + 1, 0, S.vcount - 1);

    if (input_pressed(&app->input, PP_KEY_LEFT)) {
        if (S.filter_count > 0) {
            S.filter_idx = (S.filter_idx + S.filter_count - 1) % S.filter_count;
            rebuild_view();
        }
    }
    if (input_pressed(&app->input, PP_KEY_RIGHT)) {
        if (S.filter_count > 0) {
            S.filter_idx = (S.filter_idx + 1) % S.filter_count;
            rebuild_view();
        }
    }
    if (input_pressed(&app->input, PP_KEY_L2)) toggle_pin(app);
    if (input_pressed(&app->input, PP_KEY_R2) && sel_note()) {
        S.group_sel = 0;
        S.mode = NM_SET_GROUP;
        return;
    }

    if (input_pressed(&app->input, PP_KEY_A) && S.vcount > 0) open_sel(app);
    if (input_pressed(&app->input, PP_KEY_Y)) {
        S.mode = NM_RENAME;
        S.creating = true;
        snprintf(S.name_buf, sizeof(S.name_buf), "note_%ld.txt", (long)time(NULL));
        S.path[0] = 0;
        vkb_open(&app->vkb, "NEW NOTE NAME", S.name_buf, sizeof(S.name_buf));
        S.awaiting_vkb = true;
    }
    if (input_pressed(&app->input, PP_KEY_X) && sel_note()) {
        NoteInfo *n = sel_note();
        S.mode = NM_RENAME;
        S.creating = false;
        snprintf(S.name_buf, sizeof(S.name_buf), "%s", n->name);
        storage_note_path(&app->storage, n->name, S.path, sizeof(S.path));
        vkb_open(&app->vkb, "RENAME NOTE", S.name_buf, sizeof(S.name_buf));
        S.awaiting_vkb = true;
    }
    if (input_pressed(&app->input, PP_KEY_SELECT) && sel_note()) {
        S.mode = NM_CONFIRM_DEL;
    }
    if (input_pressed(&app->input, PP_KEY_START)) {
        S.mode = NM_SEARCH;
        S.query[0] = 0;
        vkb_open(&app->vkb, "FILTER NOTES", S.query, sizeof(S.query));
        S.awaiting_vkb = true;
    }
}

static void format_row(const NoteInfo *n, char *out, size_t nout) {
    if (n->group[0])
        snprintf(out, nout, "%s[%s] %s", n->pinned ? "*" : " ", n->group, n->name);
    else
        snprintf(out, nout, "%s%s", n->pinned ? "*" : " ", n->name);
}

static void draw_set_group(App *app) {
    Gfx *g = &app->gfx;
    int lh = gfx_line_h(g);
    NoteInfo *n = sel_note();
    int cx = 32, cy = 58;
    gfx_text(g, cx, cy, "ASSIGN GROUP", g->colors.accent, 1);
    if (n) gfx_text(g, cx, cy + lh, n->name, g->colors.dim, 1);
    int list_top = cy + lh * 2 + 4;
    int entries = 1 + S.gcount + 1;
    int vis = 12;
    int start = S.group_sel - vis + 1;
    if (start < 0) start = 0;
    for (int i = start; i < entries && i < start + vis; i++) {
        char label[80];
        if (i == 0) snprintf(label, sizeof(label), "(none)");
        else if (i == entries - 1) snprintf(label, sizeof(label), "+ NEW GROUP...");
        else snprintf(label, sizeof(label), "%s", S.groups[i - 1]);
        ui_draw_list_item(g, cx, list_top + (i - start) * lh, PP_W - 100, label, i == S.group_sel);
    }
    gfx_text(g, cx, 400, "A:SELECT  B:CANCEL", g->colors.dim, 1);
}

static int count_body_lines(Gfx *g, const char *text, int cols) {
    if (!text || !text[0]) return 0;
    int n = 0;
    const char *p = text;
    char line[256];
    while (*p) {
        p = utf8_copy_line(p, line, sizeof(line), cols);
        n++;
    }
    return n;
}

static void draw(App *app) {
    Gfx *g = &app->gfx;
    int lh = gfx_line_h(g);
    ui_draw_chrome(g, "POCKETPIP // NOTES", app->tab, app->status_clock, app_tab_hints(app->tab));
    const int px = 24, py = 50, pw = PP_W - 48, ph = 380;
    gfx_panel(g, px, py, pw, ph);
    int cx = px + 8, cy = py + 8, cw = pw - 16, ch = ph - 16;

    if (S.mode == NM_SET_GROUP) {
        gfx_clip_set(g, cx, cy, cw, ch);
        draw_set_group(app);
        gfx_clip_clear(g);
        return;
    }

    if (S.mode == NM_CONFIRM_DEL) {
        NoteInfo *n = sel_note();
        gfx_text_centered(g, PP_W / 2, 180, "DELETE NOTE?", g->colors.danger, 2);
        gfx_text_centered(g, PP_W / 2, 220, n ? n->name : "?", g->colors.text, 1);
        gfx_text_centered(g, PP_W / 2, 260, "A:CONFIRM  B:CANCEL", g->colors.dim, 1);
        return;
    }

    if (S.mode == NM_EDIT) {
        char head[140];
        snprintf(head, sizeof(head), "%s%s", S.name_buf, S.dirty ? " *" : "");
        gfx_text(g, cx, cy, head, g->colors.accent, 1);
        gfx_text(g, cx, cy + lh, "A:EDIT TEXT  B:BACK  UP/DN:SCROLL", g->colors.dim, 1);
        int body_top = cy + lh * 2 + 6;
        int body_h = cy + ch - body_top;
        if (body_h < lh) body_h = lh;
        int cols = gfx_text_cols(g, cw - 8, 1);
        if (cols < 8) cols = 8;
        if (!S.body[0]) {
            gfx_text(g, cx, body_top + 8, "(empty)", g->colors.dim, 1);
            return;
        }
        int nlines = count_body_lines(g, S.body, cols);
        int vis = body_h / lh;
        if (vis < 1) vis = 1;
        int max_scroll = nlines > vis ? nlines - vis : 0;
        S.edit_scroll = ui_clamp(S.edit_scroll, 0, max_scroll);
        gfx_clip_set(g, cx, body_top, cw, body_h);
        int y = body_top - S.edit_scroll * lh;
        const char *p = S.body;
        char line[256];
        while (*p) {
            p = utf8_copy_line(p, line, sizeof(line), cols);
            if (y + lh > body_top && y < body_top + body_h)
                gfx_text_line(g, cx, y, cw - 4, line, g->colors.text, 1);
            y += lh;
        }
        gfx_clip_clear(g);
        return;
    }

    char flab[40], info[96];
    filter_label(flab, sizeof(flab));
    snprintf(info, sizeof(info), "%d/%d  GRP:%s%s%s",
             S.vcount, S.count, flab,
             S.query[0] ? "  Q:" : "", S.query[0] ? S.query : "");
    gfx_text(g, cx, cy, info, g->colors.accent, 1);
    gfx_text(g, cx, cy + lh, "L2:PIN  R2:GROUP  L/R:FILTER", g->colors.dim, 1);

    int list_top = cy + lh * 2 + 6;
    int list_h = cy + ch - list_top;
    if (list_h < lh) list_h = lh;

    if (S.vcount == 0) {
        gfx_text(g, cx, list_top + 8, "No notes. Press Y to create.", g->colors.dim, 1);
        return;
    }
    int vis = list_h / lh;
    if (vis < 1) vis = 1;
    int start = S.sel - vis + 1;
    if (start < 0) start = 0;
    gfx_clip_set(g, cx, list_top, cw, list_h);
    for (int i = start; i < S.vcount && i < start + vis; i++) {
        char label[160];
        format_row(&S.notes[S.view[i]], label, sizeof(label));
        ui_draw_list_item(g, cx, list_top + (i - start) * lh, cw - 8, label, i == S.sel);
    }
    gfx_clip_clear(g);
}

void screen_notes_register(ScreenFns *s) {
    s->enter = enter;
    s->leave = leave;
    s->update = update;
    s->draw = draw;
}
