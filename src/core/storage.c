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
    s->hijri_offset = 0;
    s->scanlines = 1;
    s->brightness = 100;
    FILE *f = fopen(st->settings_path, "r");
    if (!f) return false;
    char line[128];
    while (fgets(line, sizeof(line), f)) {
        int v;
        if (sscanf(line, "theme=%d", &v) == 1) s->theme = (ThemeId)(v % THEME_COUNT);
        else if (sscanf(line, "hijri_offset=%d", &v) == 1) {
            if (v < -3) v = -3;
            if (v > 3) v = 3;
            s->hijri_offset = v;
        } else if (sscanf(line, "scanlines=%d", &v) == 1) s->scanlines = v ? 1 : 0;
        else if (sscanf(line, "brightness=%d", &v) == 1) {
            if (v < 50) v = 50;
            if (v > 100) v = 100;
            s->brightness = v;
        }
    }
    fclose(f);
    return true;
}

bool storage_save_settings(Storage *st, const Settings *s) {
    FILE *f = fopen(st->settings_path, "w");
    if (!f) return false;
    fprintf(f, "theme=%d\n", (int)s->theme);
    fprintf(f, "hijri_offset=%d\n", s->hijri_offset);
    fprintf(f, "scanlines=%d\n", s->scanlines);
    fprintf(f, "brightness=%d\n", s->brightness);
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
