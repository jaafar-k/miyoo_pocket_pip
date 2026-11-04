#ifndef POCKETPIP_STORAGE_H
#define POCKETPIP_STORAGE_H

#include "common.h"

typedef struct {
    char root[PP_MAX_PATH];
    char data[PP_MAX_PATH];
    char journal[PP_MAX_PATH];
    char notes[PP_MAX_PATH];
    char settings_path[PP_MAX_PATH];
    char calc_path[PP_MAX_PATH];
} Storage;

bool storage_init(Storage *st, const char *argv0);
bool storage_ensure_dirs(Storage *st);

bool storage_load_settings(Storage *st, Settings *s);
bool storage_save_settings(Storage *st, const Settings *s);

bool storage_journal_path(Storage *st, const DateYMD *d, char *out, size_t n);
bool storage_read_file(const char *path, char *buf, size_t n);
bool storage_write_file(const char *path, const char *text);

bool storage_list_notes(Storage *st, char names[][PP_MAX_NAME], int max, int *count);
bool storage_note_path(Storage *st, const char *name, char *out, size_t n);
bool storage_delete_file(const char *path);
bool storage_rename_file(const char *from, const char *to);

bool storage_battery(int *percent, bool *charging);
bool storage_free_mb(const char *path, long *free_mb, long *total_mb);

#endif
