/*
 * screen_quests.c — Tasks with optional due dates (ACTIVE / COMPLETE tabs).
 *
 * Same view[] pattern as notes:
 *   quests[] = full file contents
 *   view[]   = indices of quests that belong to the current sub-tab
 *   sel      = row in view[]; sel_abs() → index in quests[]
 *
 * Naming:
 *   tab          — 0 = ACTIVE (not done), 1 = COMPLETE (done)
 *   title_buf    — VKB buffer for new/rename
 *   creating     — VKB commit should append a quest vs overwrite title
 *   due_on       — in due editor: 1 = has a due date, 0 = clear due
 *   ey,em,ed     — due editor's year/month/day working copy
 *   edit_field   — which due-editor slot is focused (on/y/m/d)
 *   edit_qi      — quests[] index being edited (stable even if view[] rebuilds)
 */
#include "../core/app.h"
#include "../core/ui.h"

typedef enum {
    QM_LIST = 0,
    QM_CONFIRM_DEL,
    QM_CONFIRM_CLEAR_DONE,
    QM_EDIT_DUE
} QuestsMode;

static struct {
    QuestsMode mode;
    Quest quests[PP_MAX_QUESTS];
    int count;
    int view[PP_MAX_QUESTS];
    int vcount;
    int sel;
    int tab; /* 0 active, 1 complete */
    char title_buf[PP_MAX_QUEST_TITLE];
    bool creating;
    bool awaiting_vkb;
    int due_on;
    int ey, em, ed;
    int edit_field; /* 0=on 1=y 2=m 3=d */
    int edit_qi;
} S;

static Quest *sel_quest(void) {
    if (S.sel < 0 || S.sel >= S.vcount) return NULL;
    int i = S.view[S.sel];
    if (i < 0 || i >= S.count) return NULL;
    return &S.quests[i];
}

/* Absolute index into quests[] for the highlighted row (−1 if none). */
static int sel_abs(void) {
    if (S.sel < 0 || S.sel >= S.vcount) return -1;
    int i = S.view[S.sel];
    if (i < 0 || i >= S.count) return -1;
    return i;
}

/* Derived list for current sub-tab (like filtering todos by completed). */
static void rebuild_view(void) {
    S.vcount = 0;
    for (int i = 0; i < S.count; i++) {
        int want_done = (S.tab == 1);
        if ((S.quests[i].done ? 1 : 0) != want_done) continue;
        S.view[S.vcount++] = i;
    }
    if (S.sel >= S.vcount) S.sel = S.vcount > 0 ? S.vcount - 1 : 0;
}

/* Active: due soonest first, undated last. Complete: keep file order. */
static void sort_active(void) {
    for (int i = 0; i < S.count; i++) {
        for (int j = i + 1; j < S.count; j++) {
            if (S.quests[i].done || S.quests[j].done) continue;
            int swap = 0;
            if (S.quests[i].has_due != S.quests[j].has_due)
                swap = !S.quests[i].has_due && S.quests[j].has_due;
            else if (S.quests[i].has_due) {
                long a = date_to_jdn(S.quests[i].due_y, S.quests[i].due_m, S.quests[i].due_d);
                long b = date_to_jdn(S.quests[j].due_y, S.quests[j].due_m, S.quests[j].due_d);
                swap = b < a;
            }
            if (swap) {
                Quest t = S.quests[i];
                S.quests[i] = S.quests[j];
                S.quests[j] = t;
            }
        }
    }
}

/* Write the in-memory quest list back to quests.txt. */
static void persist(App *app) {
    storage_save_quests(&app->storage, S.quests, S.count);
}

/* First completed quest in file order (no completion timestamp stored). */
static int oldest_completed_idx(void) {
    for (int i = 0; i < S.count; i++) {
        if (S.quests[i].done) return i;
    }
    return -1;
}

static void remove_quest_at(int ai) {
    if (ai < 0 || ai >= S.count) return;
    for (int i = ai; i < S.count - 1; i++)
        S.quests[i] = S.quests[i + 1];
    S.count--;
}

static int count_completed(void) {
    int n = 0;
    for (int i = 0; i < S.count; i++)
        if (S.quests[i].done) n++;
    return n;
}

/* Compact out every done quest; returns how many were removed. */
static int clear_completed(void) {
    int w = 0;
    for (int r = 0; r < S.count; r++) {
        if (S.quests[r].done) continue;
        if (w != r) S.quests[w] = S.quests[r];
        w++;
    }
    int dropped = S.count - w;
    S.count = w;
    return dropped;
}

static void refresh(App *app) {
    char keep[PP_MAX_QUEST_TITLE] = {0};
    Quest *cur = sel_quest();
    if (cur) snprintf(keep, sizeof(keep), "%s", cur->title);
    storage_load_quests(&app->storage, S.quests, PP_MAX_QUESTS, &S.count);
    sort_active();
    rebuild_view();
    if (keep[0]) {
        for (int i = 0; i < S.vcount; i++) {
            if (strcmp(S.quests[S.view[i]].title, keep) == 0) {
                S.sel = i;
                break;
            }
        }
    }
}

static void enter(App *app) {
    memset(&S, 0, sizeof(S));
    S.mode = QM_LIST;
    S.tab = 0;
    refresh(app);
}

static void leave(App *app) {
    persist(app); /* flush on tab leave */
}

/* Quest titles mix CRT Latin + Adir Arabic — bump EN and size rows to Adir. */
static int quest_row_h(Gfx *g) {
    int saved = g->latin_bump;
    g->latin_bump = 1;
    int en_h = 0, ar_h = 0;
    gfx_glyph_px(g, 1, NULL, &en_h);
    gfx_adir_cell_px(g, NULL, &ar_h);
    g->latin_bump = saved;
    int lh = en_h + 6;
    if (lh < ar_h + 4) lh = ar_h + 4;
    return lh;
}

static void draw_quest_item(Gfx *g, int x, int y, int w, const char *label, bool selected) {
    int saved = g->latin_bump;
    g->latin_bump = 1;
    int lh = quest_row_h(g);
    /* Center glyph cell in the taller row so Adir doesn't sit on the border. */
    int en_h = 0, ar_h = 0;
    gfx_glyph_px(g, 1, NULL, &en_h);
    gfx_adir_cell_px(g, NULL, &ar_h);
    int cell = ar_h > en_h ? ar_h : en_h;
    int ty = y + (lh - cell) / 2;
    if (ty < y) ty = y;

    if (selected) {
        gfx_fill(g, x, y - 2, w, lh + 2, g->colors.panel);
        gfx_rect(g, x, y - 2, w, lh + 2, g->colors.border);
        gfx_text(g, x + 4, ty, ">", g->colors.accent, 1);
        gfx_text_clipped(g, x + 16, ty, w - 20, label, g->colors.accent, 1);
    } else {
        gfx_text_clipped(g, x + 16, ty, w - 20, label, g->colors.text, 1);
    }
    g->latin_bump = saved;
}

static int draw_subtabs(Gfx *g, int x, int y, int w) {
    int lh = gfx_line_h(g);
    const char *labs[2] = { "ACTIVE", "COMPLETE" };
    int pad = 6, gap = 10;
    int tx = x;
    for (int i = 0; i < 2; i++) {
        int tw = gfx_text_w(g, labs[i], 1) + pad * 2;
        bool on = (i == S.tab);
        Uint32 col = on ? g->colors.accent : g->colors.dim;
        if (on) {
            gfx_fill(g, tx, y - 2, tw, lh + 2, g->colors.bg);
            gfx_rect(g, tx, y - 2, tw, lh + 2, g->colors.border);
        }
        gfx_text(g, tx + pad, y, labs[i], col, 1);
        tx += tw + gap;
        (void)w;
    }
    return lh + 4;
}

static void format_row(const Quest *q, char *out, size_t n) {
    if (q->has_due) {
        DateYMD today = date_today();
        long due = date_to_jdn(q->due_y, q->due_m, q->due_d);
        long now = date_to_jdn(today.y, today.m, today.d);
        const char *mark = "";
        if (!q->done && due < now) mark = "!";
        else if (!q->done && due == now) mark = "*";
        snprintf(out, n, "%s[%04d-%02d-%02d] %s",
                 mark, q->due_y, q->due_m, q->due_d, q->title);
    } else {
        snprintf(out, n, "%s", q->title);
    }
}

static void open_due_editor(void) {
    Quest *q = sel_quest();
    if (!q) return;
    S.edit_qi = sel_abs();
    S.due_on = q->has_due;
    if (q->has_due) {
        S.ey = q->due_y; S.em = q->due_m; S.ed = q->due_d;
    } else {
        DateYMD t = date_today();
        S.ey = t.y; S.em = t.m; S.ed = t.d;
    }
    S.edit_field = 0;
    S.mode = QM_EDIT_DUE;
}

/* VKB closed → create new quest or rename selected (creating flag picks path). */
static void finish_vkb(App *app) {
    if (!S.awaiting_vkb) return;
    S.awaiting_vkb = false;
    if (app->vkb.cancelled) {
        app->vkb.cancelled = false;
        S.creating = false;
        S.mode = QM_LIST;
        return;
    }
    if (!app->vkb.done) return;
    app->vkb.done = false;

    if (!S.title_buf[0]) {
        S.creating = false;
        S.mode = QM_LIST;
        return;
    }

    if (S.creating) {
        /* At capacity: drop oldest completed so the new active quest can fit. */
        if (S.count >= PP_MAX_QUESTS) {
            int drop = oldest_completed_idx();
            if (drop < 0) {
                S.creating = false;
                S.mode = QM_LIST;
                app_flash_status(app, "FULL");
                return;
            }
            remove_quest_at(drop);
        }
        Quest *q = &S.quests[S.count++];
        memset(q, 0, sizeof(*q));
        snprintf(q->title, sizeof(q->title), "%s", S.title_buf);
        q->done = 0;
        S.tab = 0;
        persist(app);
        sort_active();
        rebuild_view();
        for (int i = 0; i < S.vcount; i++) {
            if (strcmp(S.quests[S.view[i]].title, S.title_buf) == 0) {
                S.sel = i;
                break;
            }
        }
        S.creating = false;
        S.mode = QM_LIST;
        app_flash_status(app, "SAVED");
        return;
    }

    /* Rename / edit title */
    Quest *q = sel_quest();
    if (q) {
        snprintf(q->title, sizeof(q->title), "%s", S.title_buf);
        persist(app);
        app_flash_status(app, "SAVED");
    }
    S.mode = QM_LIST;
    rebuild_view();
}

/* Modal: ON/OFF + Y/M/D fields; A commits onto quests[edit_qi]. */
static void update_due_editor(App *app) {
    int *slot = NULL;
    int minv = 0, maxv = 1;
    if (S.edit_field == 0) {
        /* due on/off */
    } else if (S.edit_field == 1) {
        slot = &S.ey; minv = 2000; maxv = 2100;
    } else if (S.edit_field == 2) {
        slot = &S.em; minv = 1; maxv = 12;
    } else {
        slot = &S.ed; minv = 1; maxv = date_days_in_month(S.ey, S.em);
    }

    if (input_repeat(&app->input, PP_KEY_LEFT))
        S.edit_field = (S.edit_field + 3) % 4;
    if (input_repeat(&app->input, PP_KEY_RIGHT))
        S.edit_field = (S.edit_field + 1) % 4;

    if (S.edit_field == 3) maxv = date_days_in_month(S.ey, S.em);

    if (input_repeat(&app->input, PP_KEY_UP)) {
        if (S.edit_field == 0) S.due_on = S.due_on ? 0 : 1;
        else if (slot) {
            (*slot)++;
            if (*slot > maxv) *slot = minv;
        }
    }
    if (input_repeat(&app->input, PP_KEY_DOWN)) {
        if (S.edit_field == 0) S.due_on = S.due_on ? 0 : 1;
        else if (slot) {
            (*slot)--;
            if (*slot < minv) *slot = maxv;
        }
    }
    if (S.ed > date_days_in_month(S.ey, S.em))
        S.ed = date_days_in_month(S.ey, S.em);

    if (input_pressed(&app->input, PP_KEY_A) || input_pressed(&app->input, PP_KEY_START)) {
        if (S.edit_qi >= 0 && S.edit_qi < S.count) {
            Quest *q = &S.quests[S.edit_qi];
            q->has_due = S.due_on ? 1 : 0;
            if (q->has_due) {
                q->due_y = S.ey; q->due_m = S.em; q->due_d = S.ed;
            }
            persist(app);
            sort_active();
            rebuild_view();
            app_flash_status(app, "SAVED");
        }
        S.mode = QM_LIST;
    }
    if (input_pressed(&app->input, PP_KEY_B)) {
        S.mode = QM_LIST;
    }
}

static void toggle_done(App *app) {
    int ai = sel_abs();
    if (ai < 0) return;
    char keep[PP_MAX_QUEST_TITLE];
    snprintf(keep, sizeof(keep), "%s", S.quests[ai].title);
    S.quests[ai].done = S.quests[ai].done ? 0 : 1;
    persist(app);
    /* Stay on current tab; selection may vanish — that's ok */
    rebuild_view();
    app_flash_status(app, S.quests[ai].done ? "DONE" : "ACTIVE");
    (void)keep;
}

static void update(App *app, Uint32 dt) {
    (void)dt;
    /* Yield while VKB open; then modes gate like nested routes. */
    if (app->vkb.active) {
        S.awaiting_vkb = true;
        return;
    }
    finish_vkb(app);

    if (S.mode == QM_EDIT_DUE) {
        update_due_editor(app);
        return;
    }

    if (S.mode == QM_CONFIRM_DEL) {
        if (input_pressed(&app->input, PP_KEY_A)) {
            int ai = sel_abs();
            if (ai >= 0) {
                remove_quest_at(ai);
                persist(app);
                rebuild_view();
                app_flash_status(app, "DELETED");
            }
            S.mode = QM_LIST;
        }
        if (input_pressed(&app->input, PP_KEY_B)) S.mode = QM_LIST;
        return;
    }

    if (S.mode == QM_CONFIRM_CLEAR_DONE) {
        if (input_pressed(&app->input, PP_KEY_A)) {
            int n = clear_completed();
            if (n > 0) {
                persist(app);
                rebuild_view();
                app_flash_status(app, "CLEARED");
            }
            S.mode = QM_LIST;
        }
        if (input_pressed(&app->input, PP_KEY_B)) S.mode = QM_LIST;
        return;
    }

    /* LIST: browse, L/R flip ACTIVE↔COMPLETE, Y/X VKB title, R2 due, SELECT del, L2 clear done. */
    if (input_repeat(&app->input, PP_KEY_UP) && S.vcount > 0)
        S.sel = ui_clamp(S.sel - 1, 0, S.vcount - 1);
    if (input_repeat(&app->input, PP_KEY_DOWN) && S.vcount > 0)
        S.sel = ui_clamp(S.sel + 1, 0, S.vcount - 1);

    if (input_pressed(&app->input, PP_KEY_LEFT) || input_pressed(&app->input, PP_KEY_RIGHT)) {
        S.tab = S.tab ? 0 : 1;
        S.sel = 0;
        rebuild_view();
    }

    if (input_pressed(&app->input, PP_KEY_A) && sel_quest())
        toggle_done(app);

    if (input_pressed(&app->input, PP_KEY_Y)) {
        S.creating = true;
        S.title_buf[0] = 0;
        vkb_open(&app->vkb, "NEW QUEST", S.title_buf, sizeof(S.title_buf));
        S.awaiting_vkb = true;
    }

    if (input_pressed(&app->input, PP_KEY_X) && sel_quest()) {
        S.creating = false;
        snprintf(S.title_buf, sizeof(S.title_buf), "%s", sel_quest()->title);
        vkb_open(&app->vkb, "EDIT QUEST", S.title_buf, sizeof(S.title_buf));
        S.awaiting_vkb = true;
    }

    if (input_pressed(&app->input, PP_KEY_R2) && sel_quest())
        open_due_editor();

    if (input_pressed(&app->input, PP_KEY_SELECT) && sel_quest())
        S.mode = QM_CONFIRM_DEL;

    if (input_pressed(&app->input, PP_KEY_L2) && count_completed() > 0)
        S.mode = QM_CONFIRM_CLEAR_DONE;
}

static void draw_due_editor(App *app) {
    Gfx *g = &app->gfx;
    int lh = gfx_line_h(g);
    gfx_fill(g, 60, 120, PP_W - 120, 220, g->colors.panel);
    gfx_rect(g, 60, 120, PP_W - 120, 220, g->colors.accent);
    gfx_text_centered(g, PP_W / 2, 135, "QUEST DUE DATE", g->colors.accent, 1);

    char on_v[8];
    snprintf(on_v, sizeof(on_v), "%s", S.due_on ? "ON" : "OFF");
    gfx_text(g, 100, 175, "DUE", g->colors.dim, 1);
    gfx_text(g, 160, 175, on_v,
             S.edit_field == 0 ? g->colors.accent : g->colors.text, 1);

    char yb[16], mb[16], db[16];
    snprintf(yb, sizeof(yb), "%04d", S.ey);
    snprintf(mb, sizeof(mb), "%02d", S.em);
    snprintf(db, sizeof(db), "%02d", S.ed);
    Uint32 dim = S.due_on ? g->colors.text : g->colors.dim;
    gfx_text(g, 160, 210, yb, S.edit_field == 1 ? g->colors.accent : dim, 2);
    gfx_text(g, 280, 210, mb, S.edit_field == 2 ? g->colors.accent : dim, 2);
    gfx_text(g, 360, 210, db, S.edit_field == 3 ? g->colors.accent : dim, 2);

    gfx_text_centered(g, PP_W / 2, 270, "L/R FIELD  UP/DN ADJUST", g->colors.dim, 1);
    gfx_text_centered(g, PP_W / 2, 270 + lh, "A:SAVE  B:CANCEL", g->colors.dim, 1);
    (void)app;
}

static void draw(App *app) {
    Gfx *g = &app->gfx;
    int lh = gfx_line_h(g);
    ui_draw_chrome(g, "POCKETPIP // QUESTS", app->tab, app->status_clock, app_tab_hints(app->tab));
    const int px = 24, py = UI_CONTENT_Y, pw = PP_W - 48, ph = UI_CONTENT_H;
    gfx_panel(g, px, py, pw, ph);
    int cx = px + 8, cy = py + 8, cw = pw - 16, ch = ph - 16;

    if (S.mode == QM_EDIT_DUE) {
        draw_due_editor(app);
        return;
    }

    if (S.mode == QM_CONFIRM_DEL) {
        Quest *q = sel_quest();
        int saved = g->latin_bump;
        g->latin_bump = 1;
        gfx_text_centered(g, PP_W / 2, 180, "DELETE QUEST?", g->colors.danger, 2);
        gfx_text_centered(g, PP_W / 2, 220, q ? q->title : "?", g->colors.text, 1);
        g->latin_bump = saved;
        gfx_text_centered(g, PP_W / 2, 260, "A:CONFIRM  B:CANCEL", g->colors.dim, 1);
        return;
    }

    if (S.mode == QM_CONFIRM_CLEAR_DONE) {
        char msg[48];
        snprintf(msg, sizeof(msg), "Clear %d completed?", count_completed());
        gfx_text_centered(g, PP_W / 2, 180, "CLEAR COMPLETED?", g->colors.danger, 2);
        gfx_text_centered(g, PP_W / 2, 220, msg, g->colors.text, 1);
        gfx_text_centered(g, PP_W / 2, 260, "A:CONFIRM  B:CANCEL", g->colors.dim, 1);
        return;
    }

    int tabs_h = draw_subtabs(g, cx, cy, cw);
    int row_h = quest_row_h(g);
    int active_n = 0, done_n = 0;
    for (int i = 0; i < S.count; i++) {
        if (S.quests[i].done) done_n++;
        else active_n++;
    }
    char info[64];
    snprintf(info, sizeof(info), "%d shown  (%d active / %d done)",
             S.vcount, active_n, done_n);
    gfx_text(g, cx, cy + tabs_h + 2, info, g->colors.dim, 1);

    int list_top = cy + tabs_h + lh + 6;
    int list_h = cy + ch - list_top;
    if (list_h < row_h) list_h = row_h;

    if (S.vcount == 0) {
        const char *empty = S.tab == 0
            ? "No active quests. Press Y to add."
            : "No completed quests.";
        gfx_text(g, cx, list_top + 8, empty, g->colors.dim, 1);
        return;
    }

    int vis = list_h / row_h;
    if (vis < 1) vis = 1;
    int start = S.sel - vis + 1;
    if (start < 0) start = 0;
    gfx_clip_set(g, cx, list_top - 2, cw, list_h + 4);
    for (int i = start; i < S.vcount && i < start + vis; i++) {
        char label[200];
        format_row(&S.quests[S.view[i]], label, sizeof(label));
        draw_quest_item(g, cx, list_top + (i - start) * row_h, cw - 8, label, i == S.sel);
    }
    gfx_clip_clear(g);
}

void screen_quests_register(ScreenFns *s) {
    s->enter = enter;
    s->leave = leave;
    s->update = update;
    s->draw = draw;
} /* ScreenFns vtable */
