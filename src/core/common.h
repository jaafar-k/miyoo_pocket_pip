#ifndef POCKETPIP_COMMON_H
#define POCKETPIP_COMMON_H

#include <SDL/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <time.h>
#include <math.h>
#include <ctype.h>
#include <errno.h>
#include <sys/stat.h>

#ifdef _WIN32
#include <direct.h>
#include <io.h>
#define mkdir(path, mode) _mkdir(path)
#define PATH_SEP '\\'
#else
#include <unistd.h>
#include <dirent.h>
#include <sys/types.h>
#define PATH_SEP '/'
#endif

#define PP_W 640
#define PP_H 480
#define PP_FPS 30
#define PP_MAX_PATH 512
#define PP_MAX_LINE 1024
#define PP_MAX_TEXT 8192
#define PP_MAX_NAME 128
#define PP_MAX_LAPS 32
#define PP_MAX_HISTORY 32
#define PP_MAX_NOTES 128
#define PP_MAX_SEARCH 64

typedef enum {
    TAB_TIME = 0,
    TAB_CAL,
    TAB_JOURNAL,
    TAB_NOTES,
    TAB_CALC,
    TAB_SYSTEM,
    TAB_COUNT
} TabId;

typedef enum {
    THEME_GREEN = 0,
    THEME_AMBER,
    THEME_BLUE,
    THEME_COUNT
} ThemeId;

typedef struct {
    int y, m, d; /* 1-based month/day */
} DateYMD;

typedef struct {
    ThemeId theme;
    int hijri_offset; /* -3 .. +3 */
    int scanlines;    /* 0/1 */
    int brightness;   /* 50..100 */
} Settings;

#endif
