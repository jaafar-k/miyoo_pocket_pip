/*
 * screen_notes.c — Named notes with pins, groups, search, VKB edit.
 *
 * Two lists (this pattern also appears in quests):
 *   notes[0..count)  — full catalog from disk (+ pin/group meta)
 *   view[0..vcount)  — indices INTO notes[] after the current filter/search
 *   sel              — which row of *view* is highlighted (not an index into notes[])
 *
 * So the selected note is always: notes[ view[sel] ]  (see sel_note()).
 *
 * Mode machine (NM_*): only one "screen within the screen" at a time.
 * awaiting_vkb: we opened the keyboard last frame; when it closes, finish_vkb()
 * looks at `mode` to decide whether that was a rename, search, new note, etc.
 */
#include "../core/app.h"
#include "../core/ui.h"

typedef enum {
    NM_LIST,        /* browsing the filtered list */
    NM_EDIT,        /* viewing/editing note body */
    NM_RENAME,      /* VKB for filename (also used when creating) */
    NM_SEARCH,      /* VKB for substring filter */
    NM_CONFIRM_DEL, /* "really delete?" prompt */
    NM_SET_GROUP,   /* pick existing group / make new */
    NM_NEW_GROUP    /* VKB for a brand-new group name */
} NotesMode;

static struct {
    NotesMode mode;
    NoteInfo notes[PP_MAX_NOTES]; /* master list */
    int count;                    /* valid entries in notes[] */
    int view[PP_MAX_NOTES];       /* filtered indices → notes[] */
    int vcount;                   /* how many rows the list UI shows */
    int sel;                      /* highlight inside view[] */
    char body[PP_MAX_TEXT];       /* open note's text buffer */
    char path[PP_MAX_PATH];       /* full path of that note file */
    char name_buf[PP_MAX_NAME];   /* VKB target for rename / new */
    char query[PP_MAX_SEARCH];    /* search string (also filters rebuild_view) */
    char group_buf[PP_MAX_GROUP_NAME]; /* VKB target for new group */
    char groups[PP_MAX_GROUPS][PP_MAX_GROUP_NAME]; /* unique group names found */
    int gcount;
    int filter_idx;   /* 0=ALL, 1=PINNED, 2..gcount+1=group, last=UNGROUPED */
    int filter_count; /* length of that filter ring */
    int group_sel;    /* cursor inside the assign-group picker */
    int edit_scroll;  /* body scroll while NM_EDIT */
    bool dirty;       /* body changed since load — save on leave/back */
    bool awaiting_vkb;
    bool creating;    /* true if NM_RENAME should create a file, not rename */
} S;

/* Currently highlighted note, or NULL if the filtered list is empty. */
static NoteInfo *sel_note(void) {
    if (S.sel < 0 || S.sel >= S.vcount) return NULL;
    int i = S.view[S.sel];
    if (i < 0 || i >= S.count) return NULL;
    return &S.notes[i];
}

/* Collect unique group names from notes[] → drives filter tab labels. */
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

static void filter_label_at(int idx, char *out, size_t n) {
    if (idx == 0) { snprintf(out, n, "ALL"); return; }
    if (idx == 1) { snprintf(out, n, "PINNED"); return; }
    if (idx == S.filter_count - 1) { snprintf(out, n, "UNGROUPED"); return; }
    int gi = idx - 2;
    if (gi >= 0 && gi < S.gcount) snprintf(out, n, "%s", S.groups[gi]);
    else snprintf(out, n, "ALL");
}

/* Horizontal group filter tabs; scrolls so the selected tab stays visible. */
static int draw_filter_tabs(Gfx *g, int x, int y, int w) {
    int lh = gfx_line_h(g);
    int pad = 6, gap = 8;
    int tab_w[2 + PP_MAX_GROUPS + 1];
    int total = 0;
    char lab[PP_MAX_GROUP_NAME];

    if (S.filter_count <= 0) return lh;

    for (int i = 0; i < S.filter_count; i++) {
        filter_label_at(i, lab, sizeof(lab));
        tab_w[i] = gfx_text_w(g, lab, 1) + pad * 2;
        total += tab_w[i] + (i ? gap : 0);
    }

    int cue_w = gfx_text_w(g, "<", 1) + 4;
    int need_scroll = total > w;
    int strip_x = x, strip_w = w;
    if (need_scroll) {
        strip_x = x + cue_w;
        strip_w = w - cue_w * 2;
        if (strip_w < 40) strip_w = 40;
    }

    /* Scroll offset: keep selected tab inside the visible strip. */
    int sel_x = 0;
    for (int i = 0; i < S.filter_idx; i++) sel_x += tab_w[i] + gap;
    int scroll = 0;
    if (total > strip_w) {
        int sel_r = sel_x + tab_w[S.filter_idx];
        if (sel_r > strip_w) scroll = sel_r - strip_w;
        if (sel_x - scroll < 0) scroll = sel_x;
    }

    gfx_clip_set(g, strip_x, y - 2, strip_w, lh + 4);
    int tx = strip_x - scroll;
    for (int i = 0; i < S.filter_count; i++) {
        filter_label_at(i, lab, sizeof(lab));
        int tw = tab_w[i];
        bool on = (i == S.filter_idx);
        Uint32 col = on ? g->colors.accent : g->colors.dim;
        if (on) {
            gfx_fill(g, tx, y - 2, tw, lh + 2, g->colors.bg);
            gfx_rect(g, tx, y - 2, tw, lh + 2, g->colors.border);
        }
        gfx_text(g, tx + pad, y, lab, col, 1);
        tx += tw + gap;
    }
    gfx_clip_clear(g);

    if (need_scroll && scroll > 0)
        gfx_text(g, x, y, "<", g->colors.accent, 1);
    if (need_scroll && total - scroll > strip_w)
        gfx_text(g, x + w - gfx_text_w(g, ">", 1), y, ">", g->colors.accent, 1);

    return lh + 4;
}

/* Rebuild filtered index list (filter tab + optional name query). */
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

/* Re-read disk metadata; try to keep selection on the same note name. */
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
    if (S.mode == NM_EDIT && S.dirty) {
        storage_write_file(S.path, S.body);
        S.dirty = false;
        app_flash_status(app, "SAVED");
    }
}

/* VKB closed — apply rename/search/new-group/body based on current mode. */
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
        app_flash_status(app, "SAVED");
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
    /* Yield to VKB while open; then process done/cancel by current mode. */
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
            if (S.dirty) {
                storage_write_file(S.path, S.body);
                S.dirty = false;
                app_flash_status(app, "SAVED");
            }
            S.mode = NM_LIST;
            S.edit_scroll = 0;
            refresh_list(app);
            return;
        }
        if (input_pressed(&app->input, PP_KEY_A)) {
            vkb_open_body(&app->vkb, "EDIT NOTE", S.body, sizeof(S.body));
            S.awaiting_vkb = true;
        }
        if (input_repeat(&app->input, PP_KEY_UP))
            S.edit_scroll = ui_clamp(S.edit_scroll - 1, 0, 500);
        if (input_repeat(&app->input, PP_KEY_DOWN))
            S.edit_scroll = ui_clamp(S.edit_scroll + 1, 0, 500);
        return;
    }

    /* LIST mode: browse, filter tabs, pin/group, create/rename/delete/search. */
    if (input_repeat(&app->input, PP_KEY_UP) && S.vcount > 0)
        S.sel = ui_clamp(S.sel - 1, 0, S.vcount - 1);
    if (input_repeat(&app->input, PP_KEY_DOWN) && S.vcount > 0)
        S.sel = ui_clamp(S.sel + 1, 0, S.vcount - 1);

    if (input_pressed(&app->input, PP_KEY_LEFT)) {
        if (S.filter_count > 0) {
            S.filter_idx = (S.filter_idx + S.filter_count - 1) % S.filter_count;
            S.sel = 0;
            rebuild_view();
        }
    }
    if (input_pressed(&app->input, PP_KEY_RIGHT)) {
        if (S.filter_count > 0) {
            S.filter_idx = (S.filter_idx + 1) % S.filter_count;
            S.sel = 0;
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
    /* On a specific group tab, skip [group] — the tab already names it. */
    int on_group_tab = (S.filter_idx >= 2 && S.filter_idx < S.filter_count - 1);
    if (n->group[0] && !on_group_tab)
        snprintf(out, nout, "%s[%s] %s", n->pinned ? "*" : " ", n->group, n->name);
    else
        snprintf(out, nout, "%s%s", n->pinned ? "*" : " ", n->name);
}

static void draw_set_group(App *app) {
    Gfx *g = &app->gfx;
    int lh = gfx_line_h(g);
    NoteInfo *n = sel_note();
    int cx = 32, cy = UI_CONTENT_Y + 8;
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

static void draw(App *app) {
    Gfx *g = &app->gfx;
    int lh = gfx_line_h(g);
    ui_draw_chrome(g, "POCKETPIP // NOTES", app->tab, app->status_clock, app_tab_hints(app->tab));
    const int px = 24, py = UI_CONTENT_Y, pw = PP_W - 48, ph = UI_CONTENT_H;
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
        bool editing = app->vkb.active && !app->vkb.preview && app->vkb.target == S.body;
        char head[140];
        snprintf(head, sizeof(head), "%s%s", S.name_buf, S.dirty ? " *" : "");
        gfx_text(g, cx, cy, head, g->colors.accent, 1);
        if (!editing)
            gfx_text(g, cx, cy + lh, "A:EDIT TEXT  B:BACK  UP/DN:SCROLL", g->colors.dim, 1);
        int body_top = cy + (editing ? lh : lh * 2) + 6;
        int body_h = cy + ch - body_top;
        if (editing) {
            int top = vkb_top(g, &app->vkb);
            if (top - 4 < body_top + body_h) body_h = top - 4 - body_top;
        }
        if (body_h < lh) body_h = lh;
        if (!S.body[0] && !editing) {
            gfx_text(g, cx, body_top + 8, "(empty)", g->colors.dim, 1);
            return;
        }
        ui_draw_text_body(g, cx, body_top, cw, body_h, S.body,
                          editing ? (int)app->vkb.cursor : -1, &S.edit_scroll);
        return;
    }

    int tabs_h = draw_filter_tabs(g, cx, cy, cw);
    char info[96];
    snprintf(info, sizeof(info), "%d/%d%s%s",
             S.vcount, S.count,
             S.query[0] ? "  Q:" : "", S.query[0] ? S.query : "");
    gfx_text(g, cx, cy + tabs_h + 2, info, g->colors.dim, 1);

    int list_top = cy + tabs_h + lh + 6;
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
} /* ScreenFns vtable entry */
