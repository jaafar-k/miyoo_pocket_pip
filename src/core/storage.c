/*
 * Persistence helpers — plain text files, no SQL.
 * settings.cfg is key=value lines; quests/notes_meta are simple custom formats.
 * Battery/free-space probes are best-effort (Miyoo battery can fail; see todo.md).
 */
#include "storage.h"
#include "date_hijri.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/statvfs.h>
#endif

static void join2(char *out, size_t n, const char *a, const char *b) {
    snprintf(out, n, "%s%c%s", a, PATH_SEP, b);
}

static void dirname_of(const char *path, char *out, size_t n) {
    size_t len = strlen(path);
    while (len > 0 && path[len - 1] != '/' && path[len - 1] != '\\') len--;
    if (len == 0) {
        snprintf(out, n, ".");
        return;
    }
    if (len >= n) len = n - 1;
    memcpy(out, path, len);
    out[len] = 0;
}

/* Derive data/ from the executable directory so SD-card installs stay portable. */
bool storage_init(Storage *st, const char *argv0) {
    memset(st, 0, sizeof(*st));
    char base[PP_MAX_PATH];
    if (argv0 && argv0[0]) dirname_of(argv0, base, sizeof(base));
    else snprintf(base, sizeof(base), ".");
    snprintf(st->root, sizeof(st->root), "%s", base);
    join2(st->data, sizeof(st->data), st->root, "data");
    join2(st->journal, sizeof(st->journal), st->data, "journal");
    join2(st->notes, sizeof(st->notes), st->data, "notes");
    join2(st->settings_path, sizeof(st->settings_path), st->data, "settings.cfg");
    join2(st->calc_path, sizeof(st->calc_path), st->data, "calc_history.txt");
    join2(st->notes_meta_path, sizeof(st->notes_meta_path), st->data, "notes_meta.cfg");
    join2(st->quests_path, sizeof(st->quests_path), st->data, "quests.txt");
    return storage_ensure_dirs(st);
}

bool storage_ensure_dirs(Storage *st) {
    mkdir(st->data, 0755);
    mkdir(st->journal, 0755);
    mkdir(st->notes, 0755);
    return true;
}

/* Defaults first, then overlay whatever keys exist in settings.cfg. */
bool storage_load_settings(Storage *st, Settings *s) {
    s->theme = THEME_GREEN;
    s->hijri_enabled = 1;
    s->hijri_offset = 0;
    s->hijri_manual = 0;
    s->hijri_y = 1446; s->hijri_m = 1; s->hijri_d = 1;
    s->hijri_anchor_y = 2024; s->hijri_anchor_m = 1; s->hijri_anchor_d = 1;
    s->hijri_arabic = 1; /* Arabic months/events by default */
    /* Default: Tyre, Lebanon — fixed UTC+2 (Miyoo OS TZ is often UTC). */
    s->latitude = 33.27333;
    s->longitude = 35.19389;
    s->tz_auto = 0;
    s->tz_hours = 2;
    s->scanlines = 1;
    s->vignette = 0;
    s->show_seconds = 0;
    s->font_size = 1; /* Small */
    settings_font_preset_px(1, &s->font_en_px, &s->font_ar_px);
    s->highscore_2048 = 0;
    FILE *f = fopen(st->settings_path, "r");
    if (!f) return false;
    char line[128];
    int settings_ver = 1;
    int got_en = 0, got_ar = 0;
    while (fgets(line, sizeof(line), f)) {
        int v, a, b, c;
        double dv;
        if (sscanf(line, "settings_ver=%d", &v) == 1) settings_ver = v;
        else if (sscanf(line, "theme=%d", &v) == 1) s->theme = (ThemeId)(v % THEME_COUNT);
        else if (sscanf(line, "hijri_enabled=%d", &v) == 1) s->hijri_enabled = v ? 1 : 0;
        else if (sscanf(line, "hijri_offset=%d", &v) == 1) {
            if (v < -3) v = -3;
            if (v > 3) v = 3;
            s->hijri_offset = v;
        } else if (sscanf(line, "hijri_manual=%d", &v) == 1) s->hijri_manual = v ? 1 : 0;
        else if (sscanf(line, "hijri_date=%d-%d-%d", &a, &b, &c) == 3) {
            s->hijri_y = a; s->hijri_m = b; s->hijri_d = c;
        } else if (sscanf(line, "hijri_anchor=%d-%d-%d", &a, &b, &c) == 3) {
            s->hijri_anchor_y = a; s->hijri_anchor_m = b; s->hijri_anchor_d = c;
        } else if (sscanf(line, "hijri_arabic=%d", &v) == 1) s->hijri_arabic = v ? 1 : 0;
        else if (sscanf(line, "latitude=%lf", &dv) == 1) s->latitude = dv;
        else if (sscanf(line, "longitude=%lf", &dv) == 1) s->longitude = dv;
        else if (sscanf(line, "tz_auto=%d", &v) == 1) s->tz_auto = v ? 1 : 0;
        else if (sscanf(line, "tz_hours=%d", &v) == 1) s->tz_hours = v;
        else if (sscanf(line, "scanlines=%d", &v) == 1) s->scanlines = v ? 1 : 0;
        else if (sscanf(line, "vignette=%d", &v) == 1) s->vignette = v ? 1 : 0;
        else if (sscanf(line, "show_seconds=%d", &v) == 1) s->show_seconds = v ? 1 : 0;
        else if (sscanf(line, "brightness=%d", &v) == 1) {
            (void)v; /* obsolete — backlight is OS-controlled */
        } else if (sscanf(line, "font_size=%d", &v) == 1) {
            s->font_size = v;
        } else if (sscanf(line, "font_en_px=%d", &v) == 1) {
            s->font_en_px = v;
            got_en = 1;
        } else if (sscanf(line, "font_ar_px=%d", &v) == 1) {
            s->font_ar_px = v;
            got_ar = 1;
        } else if (sscanf(line, "highscore_2048=%d", &v) == 1) {
            if (v < 0) v = 0;
            s->highscore_2048 = v;
        }
        /* font_face= ignored (Libron removed; CRT + Adir only) */
    }
    fclose(f);
    /* v1: 1=normal 2=large → v2: 1=small 2=normal 3=large */
    if (settings_ver < 2) {
        if (s->font_size >= 2) s->font_size = 3;
        else s->font_size = 1;
    }
    if (s->font_size < 1) s->font_size = 1;
    if (s->font_size > 4) s->font_size = 4;
    if (s->font_size <= 3 || !got_en || !got_ar)
        settings_font_preset_px(s->font_size <= 3 ? s->font_size : 1, &s->font_en_px, &s->font_ar_px);
    if (s->font_en_px < 6) s->font_en_px = 6;
    if (s->font_en_px > 32) s->font_en_px = 32;
    if (s->font_ar_px < 12) s->font_ar_px = 12;
    if (s->font_ar_px > 48) s->font_ar_px = 48;
    if (s->latitude < -90.0) s->latitude = -90.0;
    if (s->latitude > 90.0) s->latitude = 90.0;
    if (s->longitude < -180.0) s->longitude = -180.0;
    if (s->longitude > 180.0) s->longitude = 180.0;
    if (s->tz_hours < -12) s->tz_hours = -12;
    if (s->tz_hours > 14) s->tz_hours = 14;
    return true;
}

bool storage_save_settings(Storage *st, const Settings *s) {
    FILE *f = fopen(st->settings_path, "w");
    if (!f) return false;
    fprintf(f, "settings_ver=3\n");
    fprintf(f, "theme=%d\n", (int)s->theme);
    fprintf(f, "hijri_enabled=%d\n", s->hijri_enabled);
    fprintf(f, "hijri_offset=%d\n", s->hijri_offset);
    fprintf(f, "hijri_manual=%d\n", s->hijri_manual);
    fprintf(f, "hijri_date=%d-%d-%d\n", s->hijri_y, s->hijri_m, s->hijri_d);
    fprintf(f, "hijri_anchor=%d-%d-%d\n", s->hijri_anchor_y, s->hijri_anchor_m, s->hijri_anchor_d);
    fprintf(f, "hijri_arabic=%d\n", s->hijri_arabic ? 1 : 0);
    fprintf(f, "latitude=%.5f\n", s->latitude);
    fprintf(f, "longitude=%.5f\n", s->longitude);
    fprintf(f, "tz_auto=%d\n", s->tz_auto ? 1 : 0);
    fprintf(f, "tz_hours=%d\n", s->tz_hours);
    fprintf(f, "scanlines=%d\n", s->scanlines);
    fprintf(f, "vignette=%d\n", s->vignette);
    fprintf(f, "show_seconds=%d\n", s->show_seconds ? 1 : 0);
    fprintf(f, "font_size=%d\n", s->font_size);
    fprintf(f, "font_en_px=%d\n", s->font_en_px);
    fprintf(f, "font_ar_px=%d\n", s->font_ar_px);
    fprintf(f, "highscore_2048=%d\n", s->highscore_2048);
    fclose(f);
    return true;
}

bool storage_journal_path(Storage *st, const DateYMD *d, char *out, size_t n) {
    snprintf(out, n, "%s%c%04d-%02d-%02d.txt", st->journal, PATH_SEP, d->y, d->m, d->d);
    return true;
}

bool storage_read_file(const char *path, char *buf, size_t n) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        if (n) buf[0] = 0;
        return false;
    }
    size_t got = fread(buf, 1, n > 0 ? n - 1 : 0, f);
    buf[got] = 0;
    fclose(f);
    return true;
}

bool storage_write_file(const char *path, const char *text) {
    FILE *f = fopen(path, "wb");
    if (!f) return false;
    if (text) fputs(text, f);
    fclose(f);
    return true;
}

bool storage_note_path(Storage *st, const char *name, char *out, size_t n) {
    snprintf(out, n, "%s%c%s", st->notes, PATH_SEP, name);
    return true;
}

bool storage_delete_file(const char *path) {
#ifdef _WIN32
    return DeleteFileA(path) != 0;
#else
    return unlink(path) == 0;
#endif
}

bool storage_rename_file(const char *from, const char *to) {
    return rename(from, to) == 0;
}

#ifdef _WIN32
bool storage_list_notes(Storage *st, char names[][PP_MAX_NAME], int max, int *count) {
    *count = 0;
    char pattern[PP_MAX_PATH];
    snprintf(pattern, sizeof(pattern), "%s\\*.txt", st->notes);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) return true;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        if (*count >= max) break;
        snprintf(names[*count], PP_MAX_NAME, "%s", fd.cFileName);
        (*count)++;
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    return true;
}
#else
bool storage_list_notes(Storage *st, char names[][PP_MAX_NAME], int max, int *count) {
    *count = 0;
    DIR *d = opendir(st->notes);
    if (!d) return true;
    struct dirent *ent;
    while ((ent = readdir(d)) != NULL) {
        size_t len = strlen(ent->d_name);
        if (len < 5) continue;
        if (strcmp(ent->d_name + len - 4, ".txt") != 0) continue;
        if (*count >= max) break;
        snprintf(names[*count], PP_MAX_NAME, "%s", ent->d_name);
        (*count)++;
    }
    closedir(d);
    return true;
}
#endif

static void meta_load_map(Storage *st, NoteInfo *tmp, int *tmp_count) {
    *tmp_count = 0;
    FILE *f = fopen(st->notes_meta_path, "r");
    if (!f) return;
    char line[256];
    while (fgets(line, sizeof(line), f) && *tmp_count < PP_MAX_NOTES) {
        char *nl = strchr(line, '\n');
        if (nl) *nl = 0;
        if (nl && nl > line && nl[-1] == '\r') nl[-1] = 0;
        /* name|pinned|group */
        char name[PP_MAX_NAME] = {0};
        char group[PP_MAX_GROUP_NAME] = {0};
        int pinned = 0;
        char *p1 = strchr(line, '|');
        if (!p1) continue;
        *p1 = 0;
        snprintf(name, sizeof(name), "%s", line);
        char *p2 = strchr(p1 + 1, '|');
        if (p2) {
            *p2 = 0;
            pinned = atoi(p1 + 1) ? 1 : 0;
            snprintf(group, sizeof(group), "%s", p2 + 1);
        } else {
            pinned = atoi(p1 + 1) ? 1 : 0;
        }
        if (!name[0]) continue;
        snprintf(tmp[*tmp_count].name, PP_MAX_NAME, "%s", name);
        tmp[*tmp_count].pinned = pinned;
        snprintf(tmp[*tmp_count].group, PP_MAX_GROUP_NAME, "%s", group);
        (*tmp_count)++;
    }
    fclose(f);
}

static const NoteInfo *meta_find(const NoteInfo *tmp, int n, const char *name) {
    for (int i = 0; i < n; i++) {
        if (strcmp(tmp[i].name, name) == 0) return &tmp[i];
    }
    return NULL;
}

/* Merge notes/\*.txt filenames with notes_meta.cfg (pins + groups). */
bool storage_list_notes_info(Storage *st, NoteInfo *out, int max, int *count) {
    char names[PP_MAX_NOTES][PP_MAX_NAME];
    int nfiles = 0;
    storage_list_notes(st, names, PP_MAX_NOTES, &nfiles);

    NoteInfo meta[PP_MAX_NOTES];
    int nmeta = 0;
    meta_load_map(st, meta, &nmeta);

    *count = 0;
    for (int i = 0; i < nfiles && *count < max; i++) {
        NoteInfo *dst = &out[*count];
        memset(dst, 0, sizeof(*dst));
        snprintf(dst->name, PP_MAX_NAME, "%s", names[i]);
        const NoteInfo *m = meta_find(meta, nmeta, names[i]);
        if (m) {
            dst->pinned = m->pinned;
            snprintf(dst->group, PP_MAX_GROUP_NAME, "%s", m->group);
        }
        (*count)++;
    }
    /* pinned first, then group alpha, then name alpha */
    for (int i = 0; i < *count; i++) {
        for (int j = i + 1; j < *count; j++) {
            int swap = 0;
            if (out[j].pinned != out[i].pinned) swap = out[j].pinned > out[i].pinned;
            else {
                int gc = strcmp(out[j].group, out[i].group);
                if (gc != 0) swap = gc < 0;
                else swap = strcmp(out[j].name, out[i].name) < 0;
            }
            if (swap) {
                NoteInfo t = out[i];
                out[i] = out[j];
                out[j] = t;
            }
        }
    }
    return true;
}

bool storage_notes_save_meta(Storage *st, const NoteInfo *notes, int count) {
    FILE *f = fopen(st->notes_meta_path, "w");
    if (!f) return false;
    for (int i = 0; i < count; i++) {
        if (!notes[i].pinned && !notes[i].group[0]) continue;
        fprintf(f, "%s|%d|%s\n", notes[i].name, notes[i].pinned ? 1 : 0, notes[i].group);
    }
    fclose(f);
    return true;
}

static bool notes_update_one(Storage *st, const char *name,
                             int set_pin, int pinned,
                             int set_group, const char *group) {
    NoteInfo notes[PP_MAX_NOTES];
    int count = 0;
    storage_list_notes_info(st, notes, PP_MAX_NOTES, &count);
    int found = 0;
    for (int i = 0; i < count; i++) {
        if (strcmp(notes[i].name, name) != 0) continue;
        if (set_pin) notes[i].pinned = pinned ? 1 : 0;
        if (set_group) snprintf(notes[i].group, PP_MAX_GROUP_NAME, "%s", group ? group : "");
        found = 1;
        break;
    }
    if (!found && count < PP_MAX_NOTES) {
        snprintf(notes[count].name, PP_MAX_NAME, "%s", name);
        notes[count].pinned = (set_pin && pinned) ? 1 : 0;
        if (set_group && group) snprintf(notes[count].group, PP_MAX_GROUP_NAME, "%s", group);
        else notes[count].group[0] = 0;
        count++;
        found = 1;
    }
    return found && storage_notes_save_meta(st, notes, count);
}

bool storage_notes_set_pin(Storage *st, const char *name, int pinned) {
    return notes_update_one(st, name, 1, pinned, 0, NULL);
}

bool storage_notes_set_group(Storage *st, const char *name, const char *group) {
    return notes_update_one(st, name, 0, 0, 1, group);
}

bool storage_notes_rename_meta(Storage *st, const char *from, const char *to) {
    NoteInfo notes[PP_MAX_NOTES];
    int count = 0;
    storage_list_notes_info(st, notes, PP_MAX_NOTES, &count);
    for (int i = 0; i < count; i++) {
        if (strcmp(notes[i].name, from) == 0) {
            snprintf(notes[i].name, PP_MAX_NAME, "%s", to);
            break;
        }
    }
    return storage_notes_save_meta(st, notes, count);
}

bool storage_notes_delete_meta(Storage *st, const char *name) {
    NoteInfo notes[PP_MAX_NOTES];
    int count = 0;
    storage_list_notes_info(st, notes, PP_MAX_NOTES, &count);
    int w = 0;
    for (int i = 0; i < count; i++) {
        if (strcmp(notes[i].name, name) == 0) continue;
        notes[w++] = notes[i];
    }
    return storage_notes_save_meta(st, notes, w);
}

/* Format per line: done|YYYY-MM-DD|title  (middle field may be empty = no due). */
bool storage_load_quests(Storage *st, Quest *out, int max, int *count) {
    if (count) *count = 0;
    if (!st || !out || !count || max <= 0) return false;
    FILE *f = fopen(st->quests_path, "r");
    if (!f) return true; /* empty is fine */
    char line[PP_MAX_LINE];
    while (fgets(line, sizeof(line), f) && *count < max) {
        char *nl = strchr(line, '\n');
        if (nl) *nl = 0;
        if (nl && nl > line && nl[-1] == '\r') nl[-1] = 0;
        if (!line[0] || line[0] == '#') continue;

        char *p1 = strchr(line, '|');
        if (!p1) continue;
        *p1 = 0;
        char *p2 = strchr(p1 + 1, '|');
        if (!p2) continue;
        *p2 = 0;

        Quest *q = &out[*count];
        memset(q, 0, sizeof(*q));
        q->done = atoi(line) ? 1 : 0;
        /* due: empty or YYYY-MM-DD */
        if (p1[1]) {
            int y = 0, m = 0, d = 0;
            if (sscanf(p1 + 1, "%d-%d-%d", &y, &m, &d) == 3 &&
                date_valid_gregorian(y, m, d)) {
                q->has_due = 1;
                q->due_y = y;
                q->due_m = m;
                q->due_d = d;
            }
        }
        snprintf(q->title, sizeof(q->title), "%s", p2 + 1);
        if (!q->title[0]) continue;
        (*count)++;
    }
    fclose(f);
    return true;
}

static void quest_title_sanitize(char *dst, size_t n, const char *src) {
    size_t w = 0;
    if (!dst || n == 0) return;
    if (!src) { dst[0] = 0; return; }
    for (const char *p = src; *p && w + 1 < n; p++) {
        char c = *p;
        if (c == '|' || c == '\n' || c == '\r') c = ' ';
        dst[w++] = c;
    }
    dst[w] = 0;
}

bool storage_save_quests(Storage *st, const Quest *quests, int count) {
    if (!st || (!quests && count > 0)) return false;
    FILE *f = fopen(st->quests_path, "w");
    if (!f) return false;
    fprintf(f, "# PocketPip quests: done|due|title\n");
    for (int i = 0; i < count; i++) {
        if (!quests[i].title[0]) continue;
        char title[PP_MAX_QUEST_TITLE];
        quest_title_sanitize(title, sizeof(title), quests[i].title);
        if (!title[0]) continue;
        if (quests[i].has_due) {
            fprintf(f, "%d|%04d-%02d-%02d|%s\n",
                    quests[i].done ? 1 : 0,
                    quests[i].due_y, quests[i].due_m, quests[i].due_d,
                    title);
        } else {
            fprintf(f, "%d||%s\n", quests[i].done ? 1 : 0, title);
        }
    }
    fclose(f);
    return true;
}

bool storage_battery(int *percent, bool *charging) {
    *percent = -1;
    *charging = false;
#ifdef _WIN32
    SYSTEM_POWER_STATUS ps;
    if (GetSystemPowerStatus(&ps)) {
        if (ps.BatteryLifePercent != 255) *percent = (int)ps.BatteryLifePercent;
        *charging = (ps.ACLineStatus == 1);
        return *percent >= 0;
    }
    return false;
#else
    FILE *f = fopen("/sys/class/power_supply/battery/capacity", "r");
    if (!f) f = fopen("/sys/class/power_supply/axp20x-battery/capacity", "r");
    if (f) {
        if (fscanf(f, "%d", percent) == 1) { /* ok */ }
        fclose(f);
    }
    f = fopen("/sys/class/power_supply/battery/status", "r");
    if (!f) f = fopen("/sys/class/power_supply/axp20x-battery/status", "r");
    if (f) {
        char st[32] = {0};
        if (fgets(st, sizeof(st), f)) {
            if (strncmp(st, "Charging", 8) == 0) *charging = true;
        }
        fclose(f);
    }
    return *percent >= 0;
#endif
}

bool storage_free_mb(const char *path, long *free_mb, long *total_mb) {
    *free_mb = -1;
    *total_mb = -1;
#ifdef _WIN32
    ULARGE_INTEGER avail, total, freeb;
    if (!GetDiskFreeSpaceExA(path, &avail, &total, &freeb)) return false;
    *free_mb = (long)(avail.QuadPart / (1024 * 1024));
    *total_mb = (long)(total.QuadPart / (1024 * 1024));
    return true;
#else
    struct statvfs s;
    if (statvfs(path, &s) != 0) return false;
    *free_mb = (long)((s.f_bavail * (unsigned long long)s.f_frsize) / (1024 * 1024));
    *total_mb = (long)((s.f_blocks * (unsigned long long)s.f_frsize) / (1024 * 1024));
    return true;
#endif
}

static bool path_exists(const char *path) {
#ifdef _WIN32
    DWORD a = GetFileAttributesA(path);
    return a != INVALID_FILE_ATTRIBUTES;
#else
    struct stat st;
    return stat(path, &st) == 0;
#endif
}

static bool is_dir(const char *path) {
#ifdef _WIN32
    DWORD a = GetFileAttributesA(path);
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
#else
    struct stat st;
    if (stat(path, &st) != 0) return false;
    return S_ISDIR(st.st_mode);
#endif
}

static bool copy_file_bin(const char *src, const char *dst) {
    FILE *in = fopen(src, "rb");
    if (!in) return false;
    FILE *out = fopen(dst, "wb");
    if (!out) { fclose(in); return false; }
    char buf[4096];
    size_t n;
    bool ok = true;
    while ((n = fread(buf, 1, sizeof(buf), in)) > 0) {
        if (fwrite(buf, 1, n, out) != n) { ok = false; break; }
    }
    if (ferror(in)) ok = false;
    fclose(in);
    fclose(out);
    if (!ok) storage_delete_file(dst);
    return ok;
}

/* Recursively copy src_dir → dst_dir. Counts into *files / *dirs / *errors. */
static void copy_tree(const char *src_dir, const char *dst_dir,
                      int *files, int *dirs, int *errors) {
    if (!is_dir(src_dir)) { (*errors)++; return; }
    mkdir(dst_dir, 0755);
    (*dirs)++;

#ifdef _WIN32
    char pattern[PP_MAX_PATH];
    snprintf(pattern, sizeof(pattern), "%s\\*", src_dir);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0) continue;
        char sp[PP_MAX_PATH], dp[PP_MAX_PATH];
        snprintf(sp, sizeof(sp), "%s\\%s", src_dir, fd.cFileName);
        snprintf(dp, sizeof(dp), "%s\\%s", dst_dir, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            copy_tree(sp, dp, files, dirs, errors);
        } else {
            if (copy_file_bin(sp, dp)) (*files)++;
            else (*errors)++;
        }
    } while (FindNextFileA(h, &fd));
    FindClose(h);
#else
    DIR *d = opendir(src_dir);
    if (!d) { (*errors)++; return; }
    struct dirent *ent;
    while ((ent = readdir(d)) != NULL) {
        if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) continue;
        char sp[PP_MAX_PATH], dp[PP_MAX_PATH];
        snprintf(sp, sizeof(sp), "%s/%s", src_dir, ent->d_name);
        snprintf(dp, sizeof(dp), "%s/%s", dst_dir, ent->d_name);
        if (is_dir(sp)) {
            copy_tree(sp, dp, files, dirs, errors);
        } else {
            if (copy_file_bin(sp, dp)) (*files)++;
            else (*errors)++;
        }
    }
    closedir(d);
#endif
}

/* Recursive copy data/ → backup/YYYYMMDD[_HHMMSS]/ for SD-card safety. */
bool storage_backup_data(Storage *st, StorageBackupResult *out) {
    if (out) memset(out, 0, sizeof(*out));
    if (!st || !out) return false;

    char backup_root[PP_MAX_PATH];
    join2(backup_root, sizeof(backup_root), st->root, "backup");
    mkdir(backup_root, 0755);

    time_t t = time(NULL);
    struct tm *tm = localtime(&t);
    if (!tm) return false;

    char stamp[32];
    snprintf(stamp, sizeof(stamp), "%04d%02d%02d",
             tm->tm_year + 1900, tm->tm_mon + 1, tm->tm_mday);

    char dest[PP_MAX_PATH];
    join2(dest, sizeof(dest), backup_root, stamp);
    /* Same-day re-run: keep both snapshots with a time suffix. */
    if (path_exists(dest)) {
        snprintf(stamp, sizeof(stamp), "%04d%02d%02d_%02d%02d%02d",
                 tm->tm_year + 1900, tm->tm_mon + 1, tm->tm_mday,
                 tm->tm_hour, tm->tm_min, tm->tm_sec);
        join2(dest, sizeof(dest), backup_root, stamp);
    }

    int files = 0, dirs = 0, errors = 0;
    copy_tree(st->data, dest, &files, &dirs, &errors);

    /* Manifest so the folder is self-describing on the SD card. */
    char man[PP_MAX_PATH];
    join2(man, sizeof(man), dest, "BACKUP.txt");
    FILE *f = fopen(man, "w");
    if (f) {
        fprintf(f, "PocketPip backup\n");
        fprintf(f, "version=%s\n", PP_APP_VERSION);
        fprintf(f, "stamp=%s\n", stamp);
        fprintf(f, "files=%d\n", files);
        fprintf(f, "dirs=%d\n", dirs);
        fprintf(f, "errors=%d\n", errors);
        fprintf(f, "note=Snapshot of data/ (settings, journal, notes, quests, calc). Onion-safe.\n");
        fclose(f);
        files++;
    } else {
        errors++;
    }

    out->files = files;
    out->dirs = dirs;
    out->errors = errors;
    out->ok = (errors == 0 && path_exists(dest)) ? 1 : 0;
    snprintf(out->dest, sizeof(out->dest), "%s", dest);
    snprintf(out->stamp, sizeof(out->stamp), "%s", stamp);
    return out->ok != 0;
}
