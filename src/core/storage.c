#include "storage.h"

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
    return storage_ensure_dirs(st);
}

bool storage_ensure_dirs(Storage *st) {
    mkdir(st->data, 0755);
    mkdir(st->journal, 0755);
    mkdir(st->notes, 0755);
    return true;
}

bool storage_load_settings(Storage *st, Settings *s) {
    s->theme = THEME_GREEN;
    s->hijri_enabled = 1;
    s->hijri_offset = 0;
    s->hijri_manual = 0;
    s->hijri_y = 1446; s->hijri_m = 1; s->hijri_d = 1;
    s->hijri_anchor_y = 2024; s->hijri_anchor_m = 1; s->hijri_anchor_d = 1;
    s->hijri_arabic = 1; /* Arabic months/events by default */
    /* Default: Tyre, Lebanon */
    s->latitude = 33.27333;
    s->longitude = 35.19389;
    s->scanlines = 1;
    s->brightness = 100;
    s->font_size = 1; /* Small */
    settings_font_preset_px(1, &s->font_en_px, &s->font_ar_px);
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
        else if (sscanf(line, "scanlines=%d", &v) == 1) s->scanlines = v ? 1 : 0;
        else if (sscanf(line, "brightness=%d", &v) == 1) {
            if (v < 50) v = 50;
            if (v > 100) v = 100;
            s->brightness = v;
        } else if (sscanf(line, "font_size=%d", &v) == 1) {
            s->font_size = v;
        } else if (sscanf(line, "font_en_px=%d", &v) == 1) {
            s->font_en_px = v;
            got_en = 1;
        } else if (sscanf(line, "font_ar_px=%d", &v) == 1) {
            s->font_ar_px = v;
            got_ar = 1;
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
    fprintf(f, "scanlines=%d\n", s->scanlines);
    fprintf(f, "brightness=%d\n", s->brightness);
    fprintf(f, "font_size=%d\n", s->font_size);
    fprintf(f, "font_en_px=%d\n", s->font_en_px);
    fprintf(f, "font_ar_px=%d\n", s->font_ar_px);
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
