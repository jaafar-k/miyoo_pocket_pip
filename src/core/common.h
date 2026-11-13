#ifndef POCKETPIP_COMMON_H
#define POCKETPIP_COMMON_H

/*
 * Shared constants + types pulled in by almost every .c file.
 *
 * Web analogy: a mix of "env config" (screen size, FPS) and TypeScript types
 * (TabId, Settings). Keep this header light — no heavy logic beyond tiny inlines.
 */

#include <SDL/SDL.h> // SDL (Simple DirectMedia Layer) is a cross-platform library for handling multimedia input and output, such as graphics, sound, and input devices.
#include <stdio.h> // Standard input/output library
#include <stdlib.h> // Standard library
#include <string.h> // String library
#include <stdint.h> // Integer library
#include <stdbool.h> // Boolean library
#include <time.h> // Time library
#include <math.h> // Math library
#include <ctype.h> // Character library
#include <errno.h> // Error library
#include <sys/stat.h> // System statistics library

/* Windows vs POSIX: mkdir and path separators differ; we normalize here. */
#ifdef _WIN32
#include <direct.h> // Directories library
#include <io.h>
#define mkdir(path, mode) _mkdir(path) // Define mkdir to use _mkdir which is a Windows-specific function for creating directories.
#define PATH_SEP '\\'
#else
#include <unistd.h>
#include <dirent.h>
#include <sys/types.h>
#define PATH_SEP '/'
#endif

/* Fixed framebuffer — Miyoo Mini logical resolution (and desktop window). */
#define PP_W 640
#define PP_H 480
#define PP_FPS 30
#define PP_IDLE_MS 100 /* input poll cadence when the frame is static */
#define PP_APP_VERSION "1.0"
#define PP_MAX_PATH 512
#define PP_MAX_LINE 1024
#define PP_MAX_TEXT 8192   /* journal / note body cap */
#define PP_MAX_NAME 128
#define PP_MAX_LAPS 32 
#define PP_MAX_HISTORY 32
#define PP_MAX_NOTES 128
#define PP_MAX_QUESTS 128
#define PP_MAX_QUEST_TITLE 160
#define PP_MAX_SEARCH 64
#define PP_MAX_GROUPS 16
#define PP_MAX_GROUP_NAME 32

/* Top-bar tabs, left → right. Order matches ScreenFns registration in app.c.
 * Journal is not a tab — open it from CAL (A on a day). */
typedef enum {
    TAB_TIME = 0,
    TAB_CAL,
    TAB_NOTES,
    TAB_QUESTS,
    TAB_PLAY,
    TAB_UTIL,
    TAB_SYSTEM,
    TAB_COUNT
} TabId;

typedef enum {
    THEME_GREEN = 0,
    THEME_AMBER,
    THEME_BLUE,
    THEME_PHOSPHOR_WHITE, /* CRT P4 white phosphor */
    THEME_PHOSPHOR_ICE,   /* CRT blue-white ice phosphor */
    THEME_HIGH_CONTRAST,  /* stark black / bright FG */
    THEME_MONO,           /* pure greyscale monochrome */
    THEME_COUNT         // THEME_COUNT is the number of themes
} ThemeId;

typedef struct {
    int y, m, d; /* 1-based month/day (like Date, but no time component) */
} DateYMD;

/*
 * Persisted user preferences (settings.cfg).
 * Hijri can be AUTO (civil calendar + day offset) or MANUAL (anchor a Gregorian
 * day to a specific Hijri Y/M/D and count from there).
 */
typedef struct {
    ThemeId theme;
    int hijri_enabled; /* 0=hide all Hijri UI/features, 1=on */
    int hijri_offset; /* -3 .. +3 (AUTO mode only) */
    int hijri_manual; /* 0=AUTO civil+offset, 1=MANUAL Y/M/D anchor */
    int hijri_y, hijri_m, hijri_d; /* manual Hijri date for anchor day */
    int hijri_anchor_y, hijri_anchor_m, hijri_anchor_d; /* Gregorian anchor */
    int hijri_arabic; /* 0=English labels, 1=Arabic months/events */
    /* Location for Tehran-method prayer times (decimal degrees). */
    double latitude;
    double longitude;
    /* Prayer UTC offset: auto=OS localtime, else fixed hours (Miyoo often has TZ=UTC). */
    int tz_auto;  /* 1=OS, 0=use tz_hours */
    int tz_hours; /* -12 .. +14 when manual */
    int scanlines;    /* 0/1 */
    int vignette;     /* 0/1 — darker edges/corners (chassis inset) */
    int show_seconds; /* 0/1 — clock seconds on TIME + status bar */
    int font_size;    /* 1=small, 2=normal, 3=large, 4=custom */
    int font_en_px;   /* Latin cell height in px (used when custom) */
    int font_ar_px;   /* Arabic/Adir cell height in px (used when custom) */
    int highscore_2048; /* PLAY → 2048 best score */
} Settings;

/* Preset → px. Small 8/23, Normal 12/30, Large 16/37. */
// inline is a keyword in C that tells the compiler to inline the function.
// Inlining is a technique where a function's code is copied directly into the calling code,
// instead of making a function call. This can improve performance by avoiding the overhead
// of a function call.
// However, inlining can also increase the size of the executable, so it should be used with caution.
static inline void settings_font_preset_px(int font_size, int *en_px, int *ar_px) {
    int en = 8, ar = 23;
    if (font_size == 2) { en = 12; ar = 30; }
    else if (font_size >= 3) { en = 16; ar = 37; }
    if (en_px) *en_px = en;
    if (ar_px) *ar_px = ar;
}

#endif
