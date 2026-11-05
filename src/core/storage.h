#ifndef POCKETPIP_STORAGE_H
#define POCKETPIP_STORAGE_H

/*
 * Filesystem layer — all durable state lives under data/ next to the binary.
 *
 * Web analogy: a tiny localStorage / filesystem API. Screens call these helpers
 * instead of fopen() so paths stay consistent on Windows, Linux, and Miyoo.
 *
 * Layout (see README):
 *   data/settings.cfg, journal/YYYY-MM-DD.txt, notes/\*.txt, notes_meta.cfg,
 *   quests.txt, calc_history.txt, timekeep.cfg
 */

#include "common.h"

typedef struct {
    char name[PP_MAX_NAME];
    int pinned; /* 0/1 */
    char group[PP_MAX_GROUP_NAME]; /* empty = ungrouped */
} NoteInfo;

/* One line in data/quests.txt: done|YYYY-MM-DD|title  (due empty if none) */
typedef struct {
    int done; /* 0/1 */
    int has_due; /* 0/1 */
    int due_y, due_m, due_d;
    char title[PP_MAX_QUEST_TITLE];
} Quest;

/* Resolved absolute-ish paths computed once in storage_init from argv0. */
typedef struct {
    char root[PP_MAX_PATH];
    char data[PP_MAX_PATH];
    char journal[PP_MAX_PATH];
    char notes[PP_MAX_PATH];
    char settings_path[PP_MAX_PATH];
    char calc_path[PP_MAX_PATH];
    char notes_meta_path[PP_MAX_PATH];
    char quests_path[PP_MAX_PATH];
} Storage;

bool storage_init(Storage *st, const char *argv0);
bool storage_ensure_dirs(Storage *st);

bool storage_load_settings(Storage *st, Settings *s);
bool storage_save_settings(Storage *st, const Settings *s);

bool storage_journal_path(Storage *st, const DateYMD *d, char *out, size_t n);
bool storage_read_file(const char *path, char *buf, size_t n);
bool storage_write_file(const char *path, const char *text);

bool storage_list_notes(Storage *st, char names[][PP_MAX_NAME], int max, int *count);
bool storage_list_notes_info(Storage *st, NoteInfo *out, int max, int *count);
bool storage_notes_save_meta(Storage *st, const NoteInfo *notes, int count);
bool storage_notes_set_pin(Storage *st, const char *name, int pinned);
bool storage_notes_set_group(Storage *st, const char *name, const char *group);
bool storage_notes_rename_meta(Storage *st, const char *from, const char *to);
bool storage_notes_delete_meta(Storage *st, const char *name);
bool storage_note_path(Storage *st, const char *name, char *out, size_t n);
bool storage_delete_file(const char *path);
bool storage_rename_file(const char *from, const char *to);

bool storage_load_quests(Storage *st, Quest *out, int max, int *count);
bool storage_save_quests(Storage *st, const Quest *quests, int count);

bool storage_battery(int *percent, bool *charging);
bool storage_free_mb(const char *path, long *free_mb, long *total_mb);

/* One-shot copy of data/ → backup/YYYYMMDD/ under the app root (Onion-safe). */
typedef struct {
    int ok;
    int files;
    int dirs;
    int errors;
    char dest[PP_MAX_PATH]; /* absolute path of snapshot folder */
    char stamp[32];         /* YYYYMMDD or YYYYMMDD_HHMMSS */
} StorageBackupResult;

bool storage_backup_data(Storage *st, StorageBackupResult *out);

#endif
