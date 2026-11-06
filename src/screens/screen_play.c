/*
 * screen_play.c — Mini-games hub (ROBCO, Snake, 2048, Prayers, Hadiths, Calc, Morse).
 *
 * Pattern (same as every screen):
 *   enter()  — tab became active; reset local state
 *   update() — handle input for the *current* inner mode
 *   draw()   — paint chrome + that mode's UI
 *   leave()  — tab left; flush calc / close VKB if needed
 *
 * Inner "routing": S.mode is which mini-app is open (menu vs a game).
 * Think of PLAY as a parent route and each PLAY_* as a child page.
 *
 * Naming cheat-sheet used everywhere in this file:
 *   S          — static file-local state (not on App; dies when process exits)
 *   rob_*      — ROBCO terminal hacker game
 *   sn_*       — Snake
 *   g48_*      — "game 2048" (g48 = 2048 abbreviated)
 *   pr_*       — prayer-times week browser
 *   hq_*       — hadith quotes browser
 *   morse_*    — Morse encode/decode helper
 *   dt         — milliseconds since last frame (from the main loop)
 */
#include "../core/app.h"
#include "../core/ui.h"
#include "../core/hadith_quotes.h"
#include "../core/pray_times.h"
#include "../core/date_hijri.h"
#include "../core/utf8.h"

/* Which "child page" is visible. Menu entries map to these via menu_build(). */
enum {
    PLAY_MENU = 0,
    PLAY_ROBCO,
    PLAY_SNAKE,
    PLAY_2048,
    PLAY_PRAYERS,
    PLAY_HADITHS,
    PLAY_CALC,
    PLAY_MORSE
};

enum {
    MENU_MAX = 7,        /* ROBCO..MORSE with Prayers+Hadiths when Hijri on */
    ROBCO_WORDS = 12,    /* candidates shown on the ROBCO terminal */
    ROBCO_TRIES = 4,     /* wrong guesses allowed before lockout */
    PRAY_WEEK_N = 7      /* anchor day + next 6 */
};
/* Snake playfield in *cells* (not pixels). SN_MAX = max snake body length. */
enum { SN_W = 20, SN_H = 14, SN_MAX = SN_W * SN_H };
enum { G2048_N = 4 };    /* 4×4 board */

typedef struct {
    const char *label;
    int mode; /* PLAY_* child (not PLAY_MENU) */
} PlayMenuEntry;

/* 5-letter terminals for ROBCO */
static const char *ROBCO_POOL[] = {
    "VAULT", "POWER", "ROBOT", "STEEL", "PIPBO", "RADIO", "FORCE",
    "LASER", "AMBER", "GREEN", "QUEST", "NOTES", "CLOCK", "HIJRI",
    "PANEL", "TERMS", "LOCKS", "CODES", "WIRES", "CHIPS", "BYTES",
    "DRIVE", "FLASH", "SOLID", "CRISP", "BRISK", "BLAZE", "SPARK",
    "APPLE", "BEACH", "BRICK", "CLOUD", "DREAM", "EARTH", "FLAME",
    "GHOST", "GRAPE", "GREEN", "HEART", "HOUSE", "IVORY", "JOKER",
    "KNIFE", "LEMON", "LIGHT", "MAGIC", "NIGHT", "OCEAN", "PEACE",
    "PIXEL", "QUIET", "RIVER", "STONE", "STORM", "TIGER", "VAPOR",
    "WHALE", "YOUTH", "ZEBRA", "CROWN", "DRIFT", "FROST", "GLOBE",
    "HONEY", "LASER", "METAL", "NOVEL", "ORBIT", "PRISM", "RADIO",
    "SOLAR", "TREND", "UNITY", "VAULT", "WITCH", "AMBER", "BLAZE",
    "CHESS", "DAISY", "EAGLE", "FAIRY", "GIANT", "HOTEL", "JOLLY",
    "KARMA", "LUNAR", "MANGO", "NERDY", "OPERA", "PIANO", "QUEST",
    "ROBOT", "SUGAR", "TOAST", "URBAN", "VIVID", "WITTY", "YOUNG",
    "ZESTY", "TABBY", "ABIDE", "ACORN", "ADAPT", "ADMIT", "ADORE",
    "AGILE", "ALERT", "ALIEN", "ALIVE", "ALLOY", "ALPHA", "AMPLE",
    "ANGEL", "ANGRY", "APPLY", "ARENA", "ARGUE", "ARISE", "ARMOR",
    "AROMA", "ASSET", "AUDIO", "AVOID", "AWAKE", "AWARD", "BACON",
    "BADGE", "BAKER", "BASIC", "BATON", "BEARD", "BEAST", "BEGIN",
    "BELLY", "BENCH", "BERRY", "BIRTH", "BLACK", "BLANK", "BLAST",
    "BLEAK", "BLEND", "BLISS", "BLIND", "BLOCK", "BLOOM", "BOARD",
    "BOOST", "BOUND", "BRAIN", "BRAVE", "BREAD", "BREAK", "BRIEF",
    "BROAD", "BROWN", "BRUSH", "BUILD", "BURST", "CABIN", "CABLE",
    "CANDY", "CANON", "CARGO", "CARRY", "CARVE", "CATCH", "CAUSE",
    "CHAIN", "CHAIR", "CHARM", "CHASE", "CHEAP", "CHEER", "CHEST",
    "CHIEF", "CHILD", "CHOIR", "CIVIL", "CLAIM", "CLASS", "CLEAN",
    "CLEAR", "CLERK", "CLICK", "CLIFF", "CLIMB", "CLING", "CLOCK",
    "CLOSE", "COACH", "COAST", "COLOR", "COMET", "CORAL", "COUNT",
    "COURT", "COVER", "CRACK", "CRAFT", "CRANE", "CRASH", "CRAZY",
    "CREAM", "CRIME", "CROSS", "CROWD", "CRUEL", "CURVE", "CYCLE",
    "DAILY", "DANCE", "DEATH", "DEBUT", "DECAY", "DECOR", "DELAY",
    "DELTA", "DEPTH", "DEVIL", "DIARY", "DIRTY", "DOUBT", "DOZEN",
    "DRAFT", "DRAIN", "DRAMA", "DRAWN", "DRIVE", "DROVE", "DROWN",
    "EAGER", "EARLY", "ELDER", "ELECT", "ELITE", "EMPTY", "ENEMY",
    "ENJOY", "ENTER", "ENTRY", "EQUAL", "ERROR", "ESSAY", "EVENT",
    "EVERY", "EXACT", "EXIST", "EXTRA", "FAITH", "FALSE", "FANCY",
    "FATAL", "FAULT", "FAVOR", "FEAST", "FENCE", "FERRY", "FEVER",
    "FIELD", "FINAL", "FIXED", "FLASH", "FLEET", "FLESH", "FLOAT",
    "FLOOD", "FLOOR", "FOCUS", "FORCE", "FORGE", "FORTH", "FOUND",
    "FRAME", "FRAUD", "FRESH", "FRONT", "FUNNY", "GAMER", "GAMMA",
    "GIVEN", "GLASS", "GRACE", "GRADE", "GRAND", "GRANT", "GRASS",
    "GREAT", "GROUP", "GUARD", "GUESS", "GUEST", "GUIDE", "GUILT",
    "HABIT", "HAPPY", "HARSH", "HAVEN", "HEAVY", "HENCE", "HONOR",
    "HORSE", "HUMAN", "HUMOR", "IDEAL", "IMAGE", "INDEX", "INNER",
    "INPUT", "ISSUE", "JEWEL", "JOINT", "JUDGE", "JUICE", "KNOWN",
    "LABEL", "LABOR", "LARGE", "LATER", "LAUGH", "LAYER", "LEARN",
    "LEGAL", "LEVEL", "LIMIT", "LOCAL", "LOGIC", "LOOSE", "LUCKY",
    "MAJOR", "MARCH", "MATCH", "MAYOR", "MEDIA", "MERIT", "MERRY",
    "MIGHT", "MINOR", "MODEL", "MONEY", "MONTH", "MORAL", "MOTOR",
    "MOUNT", "MOUSE", "MOUTH", "MUSIC", "NAIVE", "NERVE", "NEVER",
    "NOBLE", "NOISE", "NORTH", "OFFER", "ORDER", "OTHER", "OUTER",
    "OWNER", "PAINT", "PANEL", "PAPER", "PARTY", "PATCH", "PAUSE",
    "PHASE", "PHONE", "PHOTO", "PIECE", "PILOT", "PITCH", "PLACE",
    "PLAIN", "PLANE", "PLANT", "PLATE", "POINT", "POWER", "PRESS",
    "PRICE", "PRIDE", "PRIME", "PRINT", "PRIOR", "PROOF", "PROUD",
    "PULSE", "PURSE", "QUEEN", "QUICK", "QUOTE", "RAISE", "RANGE",
    "RAPID", "REACH", "READY", "REALM", "REBEL", "REFER", "RELAX",
    "REPLY", "RIDER", "RIGHT", "RISKY", "RIVAL", "ROUGH", "ROUND",
    "ROUTE", "ROYAL", "RURAL", "SCALE", "SCENE", "SCOPE", "SCORE",
    "SENSE", "SERVE", "SHAPE", "SHARE", "SHARP", "SHEEP", "SHELF",
    "SHELL", "SHIFT", "SHINE", "SHOCK", "SHOOT", "SHORT", "SHOWN",
    "SIGHT", "SKILL", "SLAVE", "SLEEP", "SLICE", "SLIDE", "SMALL",
    "SMART", "SMILE", "SMOKE", "SOLID", "SOLVE", "SORRY", "SOUND",
    "SOUTH", "SPACE", "SPARE", "SPEAK", "SPEED", "SPELL", "SPEND",
    "SPICE", "SPIKE", "SPINE", "SPLIT", "SPOKE", "SPORT", "STAFF",
    "STAGE", "STAKE", "STAND", "START", "STATE", "STEAM", "STEEL",
    "STEEP", "STICK", "STILL", "STOCK", "STORE", "STORY", "STRAP",
    "STRAW", "STUDY", "STYLE", "SUITE", "SUPER", "SWEET", "SWIFT",
    "SWING", "TABLE", "TAKEN", "TASTE", "TEACH", "THEME", "THICK",
    "THING", "THINK", "THIRD", "THROW", "TIGHT", "TITLE", "TODAY",
    "TOKEN", "TOTAL", "TOUCH", "TOUGH", "TOWER", "TRACE", "TRACK",
    "TRADE", "TRAIN", "TREAT", "TRIAL", "TRIBE", "TRICK", "TRUST",
    "TRUTH", "TWICE", "UNDER", "UNION", "UNTIL", "UPPER", "UPSET",
    "USAGE", "USUAL", "VALID", "VALUE", "VIDEO", "VIRUS", "VISIT",
    "VITAL", "VOICE", "WASTE", "WATCH", "WATER", "WEIRD", "WHEAT",
    "WHERE", "WHILE", "WHITE", "WHOLE", "WOMAN", "WORLD", "WORRY",
    "WORTH", "WRITE", "WRONG", "YIELD", "ZONAL", "BLUSH", "CRISP",
    "DAUNT", "ELBOW", "FLAIR", "GLOOM", "HATCH", "INLET", "JAZZY",
    "KNEEL", "LATCH", "MIRTH", "NINJA", "OASIS", "PLUCK", "QUILT",
    "ROAST", "SAVOR", "THORN", "VALOR", "WALTZ", "YEARN", "ZILCH"
};
enum { ROBCO_POOL_N = (int)(sizeof(ROBCO_POOL) / sizeof(ROBCO_POOL[0])) };

static const char *MORSE_AZ[26] = {
    ".-", "-...", "-.-.", "-..", ".", "..-.", "--.", "....", "..", ".---",
    "-.-", ".-..", "--", "-.", "---", ".--.", "--.-", ".-.", "...", "-",
    "..-", "...-", ".--", "-..-", "-.--", "--.."
};
static const char *MORSE_09[10] = {
    "-----", ".----", "..---", "...--", "....-",
    ".....", "-....", "--...", "---..", "----."
};

/*
 * All PLAY UI/game state in one blob. Only one mode's fields are "live" at a
 * time, but we keep everything together so switching games is just S.mode = …
 * (web analogy: one big useReducer state, not separate stores per game).
 */
static struct {
    int mode;       /* PLAY_* which child screen is showing */
    int menu_sel;   /* highlighted row on the menu (0..menu_n-1) */
    int menu_n;     /* live entry count from menu_build() */
    PlayMenuEntry menu[MENU_MAX];

    /* --- ROBCO (Fallout terminal) --- */
    char rob_words[ROBCO_WORDS][6]; /* the 12 five-letter options (+ NUL) */
    int rob_pass;                  /* which rob_words[] index is the password */
    int rob_sel;                   /* which word the cursor is on */
    int rob_tries;                 /* remaining wrong guesses */
    int rob_likeness[ROBCO_WORDS];  /* -1 = not guessed yet; else # matching letters */
    bool rob_won;
    bool rob_lost;

    /* --- Snake --- */
    int sn_x[SN_MAX], sn_y[SN_MAX]; /* body cells; [0] = head */
    int sn_len;                     /* how many cells are currently used */
    int sn_dx, sn_dy;               /* velocity in cells/step: (-1/0/1, -1/0/1) */
    int sn_fx, sn_fy;               /* food cell */
    int sn_score;
    Uint32 sn_acc;                  /* ms accumulated toward the next snake_step */
    bool sn_dead;
    bool sn_paused;

    /* --- 2048 --- */
    int g48[G2048_N][G2048_N]; /* tile values; 0 = empty */
    int g48_score;
    bool g48_over;            /* no moves left */

    /* --- Morse --- */
    bool morse_enc;     /* true: Latin→Morse; false: Morse→Latin */
    char morse_in[128]; /* what the user typed (via VKB) */
    char morse_out[512];/* conversion result shown on screen */
    bool morse_edit;    /* true while waiting for VKB to finish */

    /* --- Prayer week browser (Hijri-only) --- */
    DateYMD pr_anchor;  /* first day of the visible week (anchor + next 6) */
    int pr_scroll;      /* day-row offset when the week taller than the panel */
    int pr_scroll_max;  /* last frame's max scroll (for clamping input) */
    bool pr_jump;       /* Jump To date modal */
    int pr_jump_field;  /* 0=y 1=m 2=d */
    int pr_jy, pr_jm, pr_jd;

    /* --- Hadith browser --- */
    int hq_filter; /* 0 = ALL speakers; 1..N = hadith_speaker_at(filter-1) */
    int hq_idx;    /* which hadith inside the *filtered* list (not global id) */
    int hq_scroll; /* line offset when the quote body is taller than the panel */
} S;

/* Rebuild PLAY menu; Prayers + Hadiths only when Hijri features are enabled. */
static int menu_build(const App *app) {
    int n = 0;
    S.menu[n++] = (PlayMenuEntry){ "ROBCO LOCK", PLAY_ROBCO };
    S.menu[n++] = (PlayMenuEntry){ "SNAKE", PLAY_SNAKE };
    S.menu[n++] = (PlayMenuEntry){ "2048", PLAY_2048 };
    if (app && app->settings.hijri_enabled) {
        S.menu[n++] = (PlayMenuEntry){ "PRAYERS", PLAY_PRAYERS };
        S.menu[n++] = (PlayMenuEntry){ "HADITHS", PLAY_HADITHS };
    }
    S.menu[n++] = (PlayMenuEntry){ "CALCULATOR", PLAY_CALC };
    S.menu[n++] = (PlayMenuEntry){ "MORSE", PLAY_MORSE };
    S.menu_n = n;
    if (S.menu_sel >= S.menu_n) S.menu_sel = S.menu_n > 0 ? S.menu_n - 1 : 0;
    if (S.menu_sel < 0) S.menu_sel = 0;
    return S.menu_n;
}

/* Count letters that match in the same position (Fallout "likeness" hint). */
static int likeness(const char *a, const char *b) {
    int n = 0;
    for (int i = 0; a[i] && b[i]; i++)
        if (a[i] == b[i]) n++;
    return n;
}

/* Deal a fresh ROBCO puzzle: shuffle pool → take 12 → pick one as password. */
static void robco_start(void) {
    /* Fisher–Yates shuffle of indices into ROBCO_POOL (not the strings themselves). */
    int idx[ROBCO_POOL_N];
    for (int i = 0; i < ROBCO_POOL_N; i++) idx[i] = i;
    for (int i = ROBCO_POOL_N - 1; i > 0; i--) {
        int j = rand() % (i + 1);
        int t = idx[i]; idx[i] = idx[j]; idx[j] = t;
    }
    for (int i = 0; i < ROBCO_WORDS; i++) {
        snprintf(S.rob_words[i], 6, "%s", ROBCO_POOL[idx[i]]);
        S.rob_likeness[i] = -1; /* not guessed yet */
    }
    S.rob_pass = rand() % ROBCO_WORDS;
    S.rob_sel = 0;
    S.rob_tries = ROBCO_TRIES;
    S.rob_won = false;
    S.rob_lost = false;
}

/* Pick a random empty cell for food (retry a few times; fall back to 0,0). */
static void snake_place_food(void) {
    for (int n = 0; n < 200; n++) {
        int fx = rand() % SN_W, fy = rand() % SN_H;
        bool hit = false;
        for (int i = 0; i < S.sn_len; i++)
            if (S.sn_x[i] == fx && S.sn_y[i] == fy) { hit = true; break; }
        if (!hit) { S.sn_fx = fx; S.sn_fy = fy; return; }
    }
    S.sn_fx = 0; S.sn_fy = 0;
}

/* Reset snake to a length-3 worm in the middle, moving right. */
static void snake_start(void) {
    S.sn_len = 3;
    S.sn_x[0] = SN_W / 2; S.sn_y[0] = SN_H / 2;           /* head */
    S.sn_x[1] = S.sn_x[0] - 1; S.sn_y[1] = S.sn_y[0];       /* body */
    S.sn_x[2] = S.sn_x[0] - 2; S.sn_y[2] = S.sn_y[0];       /* tail */
    S.sn_dx = 1; S.sn_dy = 0; /* moving right */
    S.sn_score = 0;
    S.sn_acc = 0;
    S.sn_dead = false;
    S.sn_paused = false;
    snake_place_food();
}

/*
 * Advance the snake one cell.
 * nx/ny = proposed head. We shift the body array tail←head, then write the new head.
 * Eating food: bump sn_len (old tail cell stays occupied → grows) + new food.
 */
static void snake_step(void) {
    if (S.sn_dead || S.sn_paused) return;
    int nx = S.sn_x[0] + S.sn_dx;
    int ny = S.sn_y[0] + S.sn_dy;
    if (nx < 0 || ny < 0 || nx >= SN_W || ny >= SN_H) { S.sn_dead = true; return; }
    for (int i = 0; i < S.sn_len; i++)
        if (S.sn_x[i] == nx && S.sn_y[i] == ny) { S.sn_dead = true; return; }
    /* Shift body toward the tail end so index 0 is free for the new head. */
    for (int i = S.sn_len; i > 0; i--) {
        S.sn_x[i] = S.sn_x[i - 1];
        S.sn_y[i] = S.sn_y[i - 1];
    }
    S.sn_x[0] = nx; S.sn_y[0] = ny;
    if (nx == S.sn_fx && ny == S.sn_fy) {
        if (S.sn_len < SN_MAX - 1) S.sn_len++;
        S.sn_score += 10;
        snake_place_food();
    }
}

/* Place a 2 (90%) or 4 (10%) on a random empty tile. */
static void g48_spawn(void) {
    int empty[G2048_N * G2048_N][2], n = 0; /* list of [row,col] empties */
    for (int r = 0; r < G2048_N; r++)
        for (int c = 0; c < G2048_N; c++)
            if (!S.g48[r][c]) { empty[n][0] = r; empty[n][1] = c; n++; }
    if (!n) return;
    int i = rand() % n;
    S.g48[empty[i][0]][empty[i][1]] = (rand() % 10 == 0) ? 4 : 2;
}

/* True if any empty cell OR any two equal neighbors can still merge. */
static bool g48_can_move(void) {
    for (int r = 0; r < G2048_N; r++)
        for (int c = 0; c < G2048_N; c++) {
            if (!S.g48[r][c]) return true;
            if (c + 1 < G2048_N && S.g48[r][c] == S.g48[r][c + 1]) return true;
            if (r + 1 < G2048_N && S.g48[r][c] == S.g48[r + 1][c]) return true;
        }
    return false;
}

static void g48_start(void) {
    memset(S.g48, 0, sizeof(S.g48));
    S.g48_score = 0;
    S.g48_over = false;
    g48_spawn();
    g48_spawn(); /* classic 2048 starts with two tiles */
}

/*
 * Slide + merge one row/column toward index 0 ("left").
 * Other directions call this after reversing/transposing into a temp line.
 * Returns true if the line actually changed (needed to know whether to spawn).
 */
static bool g48_line_left(int *line) {
    int tmp[G2048_N], n = 0;
    bool changed = false;
    for (int i = 0; i < G2048_N; i++) if (line[i]) tmp[n++] = line[i];
    while (n < G2048_N) tmp[n++] = 0;
    for (int i = 0; i < G2048_N - 1; i++) {
        if (tmp[i] && tmp[i] == tmp[i + 1]) {
            tmp[i] *= 2;
            S.g48_score += tmp[i];
            for (int j = i + 1; j < G2048_N - 1; j++) tmp[j] = tmp[j + 1];
            tmp[G2048_N - 1] = 0;
        }
    }
    for (int i = 0; i < G2048_N; i++) {
        if (line[i] != tmp[i]) changed = true;
        line[i] = tmp[i];
    }
    return changed;
}

static void g48_update_highscore(App *app) {
    if (S.g48_score <= app->settings.highscore_2048) return;
    app->settings.highscore_2048 = S.g48_score;
    app_save_settings(app);
}

/* dx/dy are direction of the swipe: (-1,0)=left, (1,0)=right, (0,-1)=up, (0,1)=down. */
static void g48_move(App *app, int dx, int dy) {
    if (S.g48_over) return;
    bool moved = false;
    if (dx < 0) { /* left — each row already faces "left" */
        for (int r = 0; r < G2048_N; r++)
            if (g48_line_left(S.g48[r])) moved = true;
    } else if (dx > 0) { /* right — reverse row, slide left, reverse back */
        for (int r = 0; r < G2048_N; r++) {
            int line[G2048_N];
            for (int c = 0; c < G2048_N; c++) line[c] = S.g48[r][G2048_N - 1 - c];
            if (g48_line_left(line)) moved = true;
            for (int c = 0; c < G2048_N; c++) S.g48[r][G2048_N - 1 - c] = line[c];
        }
    } else if (dy < 0) { /* up */
        for (int c = 0; c < G2048_N; c++) {
            int line[G2048_N];
            for (int r = 0; r < G2048_N; r++) line[r] = S.g48[r][c];
            if (g48_line_left(line)) moved = true;
            for (int r = 0; r < G2048_N; r++) S.g48[r][c] = line[r];
        }
    } else if (dy > 0) { /* down */
        for (int c = 0; c < G2048_N; c++) {
            int line[G2048_N];
            for (int r = 0; r < G2048_N; r++) line[r] = S.g48[G2048_N - 1 - r][c];
            if (g48_line_left(line)) moved = true;
            for (int r = 0; r < G2048_N; r++) S.g48[G2048_N - 1 - r][c] = line[r];
        }
    }
    if (moved) {
        g48_update_highscore(app);
        g48_spawn();
        if (!g48_can_move()) S.g48_over = true;
    }
}

/* Latin char → Morse string (e.g. 'A' → ".-"). Space becomes "/" (word gap). */
static const char *morse_for_ch(char c) {
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    if (c >= 'A' && c <= 'Z') return MORSE_AZ[c - 'A'];
    if (c >= '0' && c <= '9') return MORSE_09[c - '0'];
    if (c == ' ') return "/";
    return NULL;
}

/* Morse token → Latin char. Unknown codes become '?'. */
static char ch_for_morse(const char *code) {
    for (int i = 0; i < 26; i++)
        if (strcmp(MORSE_AZ[i], code) == 0) return (char)('A' + i);
    for (int i = 0; i < 10; i++)
        if (strcmp(MORSE_09[i], code) == 0) return (char)('0' + i);
    if (strcmp(code, "/") == 0) return ' ';
    return '?';
}

/* Recompute morse_out from morse_in using the current enc/dec direction. */
static void morse_refresh(void) {
    S.morse_out[0] = 0;
    if (S.morse_enc) {
        size_t o = 0;
        for (const char *p = S.morse_in; *p && o + 8 < sizeof(S.morse_out); p++) {
            const char *m = morse_for_ch(*p);
            if (!m) continue;
            size_t n = strlen(m);
            if (o) S.morse_out[o++] = ' ';
            memcpy(S.morse_out + o, m, n);
            o += n;
            S.morse_out[o] = 0;
        }
    } else {
        /* tokens: space-separated Morse; / = word space already a token */
        char buf[128];
        snprintf(buf, sizeof(buf), "%s", S.morse_in);
        size_t o = 0;
        char *tok = strtok(buf, " \t");
        while (tok && o + 2 < sizeof(S.morse_out)) {
            char c = ch_for_morse(tok);
            S.morse_out[o++] = c;
            S.morse_out[o] = 0;
            tok = strtok(NULL, " \t");
        }
    }
}

static void morse_start(void) {
    S.morse_enc = true;
    S.morse_in[0] = 0;
    S.morse_out[0] = 0;
    S.morse_edit = false;
}

/* How many hadiths match the current speaker filter (0 = all). */
static int hq_filtered_count(void) {
    int total = hadith_count();
    if (S.hq_filter <= 0) return total;
    int want = S.hq_filter - 1;
    int n = 0;
    for (int i = 0; i < total; i++) {
        const char *sp = NULL;
        hadith_get(i, &sp, NULL);
        if (hadith_speaker_match(want, sp)) n++;
    }
    return n;
}

/*
 * fi = index into the *filtered* list (0..count-1), not the global quote id.
 * Walks the full catalog and skips non-matching speakers until fi hits.
 */
static void hq_get_filtered(int fi, const char **speaker, const char **text) {
    int total = hadith_count();
    if (S.hq_filter <= 0) {
        hadith_get(fi, speaker, text);
        return;
    }
    int want = S.hq_filter - 1;
    int n = 0;
    for (int i = 0; i < total; i++) {
        const char *sp = NULL, *tx = NULL;
        hadith_get(i, &sp, &tx);
        if (!hadith_speaker_match(want, sp)) continue;
        if (n == fi) {
            if (speaker) *speaker = sp;
            if (text) *text = tx;
            return;
        }
        n++;
    }
    if (speaker) *speaker = "";
    if (text) *text = "";
}

static void hadiths_start(void) {
    S.hq_filter = 0;
    S.hq_idx = 0;
    S.hq_scroll = 0;
}

static void pr_shift_days(int delta) {
    long j = date_to_jdn(S.pr_anchor.y, S.pr_anchor.m, S.pr_anchor.d) + delta;
    date_from_jdn(j, &S.pr_anchor.y, &S.pr_anchor.m, &S.pr_anchor.d);
    S.pr_scroll = 0;
}

static void pr_shift_months(int delta) {
    int y = S.pr_anchor.y;
    int m = S.pr_anchor.m + delta;
    int d = S.pr_anchor.d;
    while (m < 1) { m += 12; y--; }
    while (m > 12) { m -= 12; y++; }
    if (y < 1) y = 1;
    if (y > 9999) y = 9999;
    int dim = date_days_in_month(y, m);
    if (d > dim) d = dim;
    S.pr_anchor.y = y;
    S.pr_anchor.m = m;
    S.pr_anchor.d = d;
    S.pr_scroll = 0;
}

/* ISO-8601 week (Mon–Sun): week year, 1-based week, and weeks in that year (52/53). */
static void pr_iso_week(int y, int m, int d, int *week, int *wyear, int *total) {
    int wd = date_weekday(y, m, d); /* 0=Sun .. 6=Sat */
    int iso_dow = (wd == 0) ? 7 : wd; /* Mon=1 .. Sun=7 */
    long thu = date_to_jdn(y, m, d) + (4 - iso_dow);
    int ty, tm, td;
    date_from_jdn(thu, &ty, &tm, &td);

    long jan4 = date_to_jdn(ty, 1, 4);
    int j4wd = date_weekday(ty, 1, 4);
    int j4iso = (j4wd == 0) ? 7 : j4wd;
    long week1_thu = jan4 + (4 - j4iso);
    int w = (int)((thu - week1_thu) / 7) + 1;

    /* Dec 28 is always in the last ISO week of its year. */
    long dec28 = date_to_jdn(ty, 12, 28);
    int dwd = date_weekday(ty, 12, 28);
    int diso = (dwd == 0) ? 7 : dwd;
    long last_thu = dec28 + (4 - diso);
    int tot = (int)((last_thu - week1_thu) / 7) + 1;

    if (week) *week = w;
    if (wyear) *wyear = ty;
    if (total) *total = tot;
}

static void prayers_start(void) {
    S.pr_anchor = date_today(); /* today + next 6 days */
    S.pr_scroll = 0;
    S.pr_scroll_max = 0;
    S.pr_jump = false;
    S.pr_jump_field = 0;
    S.pr_jy = S.pr_anchor.y;
    S.pr_jm = S.pr_anchor.m;
    S.pr_jd = S.pr_anchor.d;
}

/* Tab focused: seed RNG once per process, always land on the menu. */
static void enter(App *app) {
    static bool seeded;
    if (!seeded) { srand((unsigned)time(NULL)); seeded = true; }
    memset(&S, 0, sizeof(S));
    S.mode = PLAY_MENU;
    S.menu_sel = 0;
    menu_build(app);
}

/* Tab left: persist calc if open; abort Morse VKB so it doesn't stay modal. */
static void leave(App *app) {
    if (S.mode == PLAY_CALC) calc_leave(app);
    if (app->vkb.active) vkb_close(&app->vkb);
}

/* Enter a child game. `mode` is a PLAY_* value (not a menu index). */
static void start_mode(App *app, int mode) {
    if (S.mode == PLAY_CALC) calc_leave(app); /* leaving calc mid-session → save history */
    /* Hijri-gated modes: bounce to menu if setting flipped off while elsewhere. */
    if ((mode == PLAY_PRAYERS || mode == PLAY_HADITHS) && !app->settings.hijri_enabled) {
        S.mode = PLAY_MENU;
        menu_build(app);
        return;
    }
    S.mode = mode;
    if (mode == PLAY_ROBCO) robco_start();
    else if (mode == PLAY_SNAKE) snake_start();
    else if (mode == PLAY_2048) g48_start();
    else if (mode == PLAY_PRAYERS) prayers_start();
    else if (mode == PLAY_HADITHS) hadiths_start();
    else if (mode == PLAY_CALC) calc_enter(app);
    else if (mode == PLAY_MORSE) morse_start();
}

static void update_menu(App *app) {
    menu_build(app);
    int n = S.menu_n;
    if (n <= 0) return;
    if (input_repeat(&app->input, PP_KEY_UP))
        S.menu_sel = (S.menu_sel + n - 1) % n;
    if (input_repeat(&app->input, PP_KEY_DOWN))
        S.menu_sel = (S.menu_sel + 1) % n;
    if (input_pressed(&app->input, PP_KEY_A) || input_pressed(&app->input, PP_KEY_START))
        start_mode(app, S.menu[S.menu_sel].mode);
}

static void update_prayers_jump(App *app) {
    int *slot = S.pr_jump_field == 0 ? &S.pr_jy
              : (S.pr_jump_field == 1 ? &S.pr_jm : &S.pr_jd);
    int maxv = S.pr_jump_field == 0 ? 9999 : (S.pr_jump_field == 1 ? 12 : 31);
    int minv = S.pr_jump_field == 0 ? 1 : 1;
    if (input_repeat(&app->input, PP_KEY_LEFT))
        S.pr_jump_field = (S.pr_jump_field + 2) % 3;
    if (input_repeat(&app->input, PP_KEY_RIGHT))
        S.pr_jump_field = (S.pr_jump_field + 1) % 3;
    if (S.pr_jump_field == 2)
        maxv = date_days_in_month(S.pr_jy, S.pr_jm);
    if (input_repeat(&app->input, PP_KEY_UP)) {
        (*slot)++;
        if (*slot > maxv) *slot = minv;
    }
    if (input_repeat(&app->input, PP_KEY_DOWN)) {
        (*slot)--;
        if (*slot < minv) *slot = maxv;
    }
    if (S.pr_jd > date_days_in_month(S.pr_jy, S.pr_jm))
        S.pr_jd = date_days_in_month(S.pr_jy, S.pr_jm);
    if (input_pressed(&app->input, PP_KEY_A)) {
        if (date_valid_gregorian(S.pr_jy, S.pr_jm, S.pr_jd)) {
            S.pr_anchor.y = S.pr_jy;
            S.pr_anchor.m = S.pr_jm;
            S.pr_anchor.d = S.pr_jd;
            S.pr_scroll = 0;
        }
        S.pr_jump = false;
    }
    if (input_pressed(&app->input, PP_KEY_B) || input_pressed(&app->input, PP_KEY_X))
        S.pr_jump = false;
}

static void update_prayers(App *app) {
    if (!app->settings.hijri_enabled) {
        S.mode = PLAY_MENU;
        menu_build(app);
        return;
    }
    if (S.pr_jump) { update_prayers_jump(app); return; }
    if (input_pressed(&app->input, PP_KEY_B)) { S.mode = PLAY_MENU; return; }
    /* Left/Right = ±1 week; L2/R2 = ±1 month; Up/Down scroll overflow rows. */
    if (input_repeat(&app->input, PP_KEY_LEFT)) pr_shift_days(-PRAY_WEEK_N);
    if (input_repeat(&app->input, PP_KEY_RIGHT)) pr_shift_days(PRAY_WEEK_N);
    if (input_repeat(&app->input, PP_KEY_L2)) pr_shift_months(-1);
    if (input_repeat(&app->input, PP_KEY_R2)) pr_shift_months(1);
    if (input_repeat(&app->input, PP_KEY_UP))
        S.pr_scroll = ui_clamp(S.pr_scroll - 1, 0, S.pr_scroll_max);
    if (input_repeat(&app->input, PP_KEY_DOWN))
        S.pr_scroll = ui_clamp(S.pr_scroll + 1, 0, S.pr_scroll_max);
    if (input_pressed(&app->input, PP_KEY_X)) {
        S.pr_jump = true;
        S.pr_jump_field = 0;
        S.pr_jy = S.pr_anchor.y;
        S.pr_jm = S.pr_anchor.m;
        S.pr_jd = S.pr_anchor.d;
    }
    if (input_pressed(&app->input, PP_KEY_Y)) {
        S.pr_anchor = date_today();
        S.pr_scroll = 0;
        app_flash_status(app, "TODAY");
    }
}

/* calc_update returns true when the user pressed B to leave the calculator. */
static void update_calc(App *app, Uint32 dt) {
    if (calc_update(app, dt)) {
        calc_leave(app);
        S.mode = PLAY_MENU;
    }
}

static void update_hadiths(App *app) {
    if (!app->settings.hijri_enabled) {
        S.mode = PLAY_MENU;
        menu_build(app);
        return;
    }
    if (input_pressed(&app->input, PP_KEY_B)) { S.mode = PLAY_MENU; return; }

    int sp_n = hadith_speaker_count();
    int filter_n = sp_n + 1; /* ALL + speakers */
    if (input_pressed(&app->input, PP_KEY_LEFT) || input_pressed(&app->input, PP_KEY_L2)) {
        S.hq_filter = (S.hq_filter + filter_n - 1) % filter_n;
        S.hq_idx = 0;
        S.hq_scroll = 0;
    }
    if (input_pressed(&app->input, PP_KEY_RIGHT) || input_pressed(&app->input, PP_KEY_R2)) {
        S.hq_filter = (S.hq_filter + 1) % filter_n;
        S.hq_idx = 0;
        S.hq_scroll = 0;
    }

    int n = hq_filtered_count();
    if (n <= 0) return;
    if (S.hq_idx >= n) S.hq_idx = n - 1;
    if (input_pressed(&app->input, PP_KEY_A) || input_pressed(&app->input, PP_KEY_START)) {
        /* Random within the current imam filter (avoid re-picking the same when n>1). */
        int r = rand() % n;
        if (n > 1 && r == S.hq_idx) r = (r + 1 + rand() % (n - 1)) % n;
        S.hq_idx = r;
        S.hq_scroll = 0;
        app_flash_status(app, "RANDOM");
    }
    if (input_repeat(&app->input, PP_KEY_UP)) {
        S.hq_idx = (S.hq_idx + n - 1) % n;
        S.hq_scroll = 0;
    }
    if (input_repeat(&app->input, PP_KEY_DOWN)) {
        S.hq_idx = (S.hq_idx + 1) % n;
        S.hq_scroll = 0;
    }
    if (input_repeat(&app->input, PP_KEY_Y)) S.hq_scroll = (S.hq_scroll > 0) ? S.hq_scroll - 1 : 0;
    if (input_repeat(&app->input, PP_KEY_X)) S.hq_scroll++;
}

/*
 * ROBCO words are laid out in 2 columns. rob_sel is a flat index 0..11;
 * we convert to (col,row), move, then flatten back: sel = col * per + row.
 */
static void update_robco(App *app) {
    const int cols = 2;
    const int per = (ROBCO_WORDS + cols - 1) / cols; /* rows per column */
    if (input_pressed(&app->input, PP_KEY_B)) { S.mode = PLAY_MENU; return; }
    if (input_pressed(&app->input, PP_KEY_Y)) { robco_start(); return; }
    if (S.rob_won || S.rob_lost) return; /* input frozen after win/lose (Y resets) */
    int col = S.rob_sel / per;
    int row = S.rob_sel % per;
    if (input_repeat(&app->input, PP_KEY_UP))
        row = (row + per - 1) % per;
    if (input_repeat(&app->input, PP_KEY_DOWN))
        row = (row + 1) % per;
    if (input_repeat(&app->input, PP_KEY_LEFT))
        col = (col + cols - 1) % cols;
    if (input_repeat(&app->input, PP_KEY_RIGHT))
        col = (col + 1) % cols;
    S.rob_sel = col * per + row;
    if (input_pressed(&app->input, PP_KEY_A)) {
        if (S.rob_sel == S.rob_pass) {
            S.rob_won = true;
            S.rob_likeness[S.rob_sel] = 5;
        } else {
            S.rob_likeness[S.rob_sel] = likeness(S.rob_words[S.rob_sel], S.rob_words[S.rob_pass]);
            S.rob_tries--;
            if (S.rob_tries <= 0) S.rob_lost = true;
        }
    }
}

static void update_snake(App *app, Uint32 dt) {
    if (input_pressed(&app->input, PP_KEY_B)) { S.mode = PLAY_MENU; return; }
    if (input_pressed(&app->input, PP_KEY_Y)) { snake_start(); return; }
    if (input_pressed(&app->input, PP_KEY_A)) { S.sn_paused = !S.sn_paused; return; }
    if (S.sn_dead) return;
    /* Block 180° reverse (e.g. can't go left while dx==+1) — that would self-hit next step. */
    if (input_pressed(&app->input, PP_KEY_UP) && S.sn_dy == 0) { S.sn_dx = 0; S.sn_dy = -1; }
    else if (input_pressed(&app->input, PP_KEY_DOWN) && S.sn_dy == 0) { S.sn_dx = 0; S.sn_dy = 1; }
    else if (input_pressed(&app->input, PP_KEY_LEFT) && S.sn_dx == 0) { S.sn_dx = -1; S.sn_dy = 0; }
    else if (input_pressed(&app->input, PP_KEY_RIGHT) && S.sn_dx == 0) { S.sn_dx = 1; S.sn_dy = 0; }
    /*
     * Fixed timestep: bank dt into sn_acc; every 140ms consume one snake_step.
     * Keeps speed steady even if FPS hiccups (classic game-loop pattern).
     */
    S.sn_acc += dt;
    Uint32 step = 140;
    while (S.sn_acc >= step) {
        S.sn_acc -= step;
        snake_step();
    }
}

static void update_2048(App *app) {
    if (input_pressed(&app->input, PP_KEY_B)) { S.mode = PLAY_MENU; return; }
    if (input_pressed(&app->input, PP_KEY_Y)) { g48_start(); return; }
    if (S.g48_over) return;
    if (input_pressed(&app->input, PP_KEY_LEFT)) g48_move(app, -1, 0);
    else if (input_pressed(&app->input, PP_KEY_RIGHT)) g48_move(app, 1, 0);
    else if (input_pressed(&app->input, PP_KEY_UP)) g48_move(app, 0, -1);
    else if (input_pressed(&app->input, PP_KEY_DOWN)) g48_move(app, 0, 1);
}

/* Encode/decode helper; A opens VKB into morse_in, then morse_refresh(). */
static void update_morse(App *app) {
    if (S.morse_edit) {
        if (!app->vkb.active) {
            S.morse_edit = false;
            if (!app->vkb.cancelled) morse_refresh();
        }
        return;
    }
    if (input_pressed(&app->input, PP_KEY_B)) { S.mode = PLAY_MENU; return; }
    if (input_pressed(&app->input, PP_KEY_Y)) {
        S.morse_enc = !S.morse_enc;
        S.morse_in[0] = 0;
        S.morse_out[0] = 0;
        return;
    }
    if (input_pressed(&app->input, PP_KEY_A) || input_pressed(&app->input, PP_KEY_START)) {
        const char *title = S.morse_enc ? "MORSE ENC" : "MORSE DEC (. - /)";
        vkb_open(&app->vkb, title, S.morse_in, sizeof(S.morse_in));
        S.morse_edit = true;
    }
}

/* Dispatch by mode — like a nested <Routes> under the Play tab. */
static void update(App *app, Uint32 dt) {
    switch (S.mode) {
    case PLAY_MENU:    update_menu(app); break;
    case PLAY_ROBCO:   update_robco(app); break;
    case PLAY_SNAKE:   update_snake(app, dt); break;
    case PLAY_2048:    update_2048(app); break;
    case PLAY_PRAYERS: update_prayers(app); break;
    case PLAY_HADITHS: update_hadiths(app); break;
    case PLAY_CALC:    update_calc(app, dt); break;
    case PLAY_MORSE:   update_morse(app); break;
    }
}

static const char *hints_for_mode(void) {
    switch (S.mode) {
    case PLAY_ROBCO:   return "D-PAD:WORD  A:ENTRY  Y:RESET  B:BACK";
    case PLAY_SNAKE:   return "D-PAD:MOVE  A:PAUSE  Y:RESET  B:BACK";
    case PLAY_2048:    return "D-PAD:SLIDE  Y:RESET  B:BACK";
    case PLAY_PRAYERS:
        return S.pr_jump
            ? "L/R:FIELD  UP/DN:ADJUST  A:GO  B:CANCEL"
            : "L/R:WEEK  L2/R2:MONTH  UP/DN:SCROLL  X:JUMP  Y:TODAY  B:BACK";
    case PLAY_HADITHS: return "A:RANDOM  L/R:FILTER  UP/DN:HADITH  X/Y:SCROLL  B:BACK";
    case PLAY_CALC:    return calc_hints();
    case PLAY_MORSE:   return "A:EDIT  Y:ENC/DEC  B:BACK";
    default: return "UP/DN:ITEM  A:PLAY  MENU:QUIT";
    }
}

static void draw_menu(Gfx *g, App *app, int py) {
    menu_build(app);
    gfx_panel(g, 80, py, PP_W - 160, UI_CONTENT_H);
    gfx_text(g, 100, py + 16, "SELECT PROGRAM", g->colors.accent, 1);
    int row_h = (S.menu_n > 6) ? 22 : 24;
    for (int i = 0; i < S.menu_n; i++) {
        char line[40];
        snprintf(line, sizeof(line), "%d. %s", i + 1, S.menu[i].label);
        ui_draw_list_item(g, 100, py + 48 + i * row_h, PP_W - 220, line, i == S.menu_sel);
    }
}

/* Adir-safe ＜name＞ so L/R cycling reads as a filter chip (RTL mirrors brackets). */
static size_t hq_put_cp(char *buf, size_t n, size_t pos, unsigned cp) {
    if (pos + 1 >= n) return pos;
    int w = utf8_put(buf + pos, n - pos, cp);
    return (w > 0) ? pos + (size_t)w : pos;
}

static void hq_filter_chip(char *out, size_t n, const char *name) {
    size_t p = 0;
    out[0] = 0;
    p = hq_put_cp(out, n, p, 0xFF1C); /* fullwidth < — Adir, mirrors in RTL */
    p = hq_put_cp(out, n, p, ' ');
    if (name && name[0]) {
        size_t len = strlen(name);
        if (p + len + 8 < n) {
            memcpy(out + p, name, len);
            p += len;
            out[p] = 0;
        }
    }
    p = hq_put_cp(out, n, p, ' ');
    hq_put_cp(out, n, p, 0xFF1E); /* fullwidth > */
}

/* Soft-wrap by measured Adir/CRT pixel width (not Latin column count). */
static const char *hq_copy_line_px(Gfx *g, const char *s, char *out, size_t out_cap, int max_w) {
    if (!s || !out || out_cap == 0) return s;
    size_t o = 0;
    /* Soft break: out length to keep + input resume pointer (space excluded, Arabic ، kept). */
    size_t brk_o = (size_t)-1;
    const char *brk_s = NULL;
    out[0] = 0;

    while (*s) {
        if (*s == '\n') { s++; break; }
        if (*s == '\r') { s++; continue; }

        const char *before = s;
        unsigned cp = utf8_next(&s);
        size_t n = (size_t)(s - before);
        if (o + n >= out_cap) { s = before; break; }

        char trial[512];
        if (o + n + 1 > sizeof(trial)) { s = before; break; }
        memcpy(trial, out, o);
        memcpy(trial + o, before, n);
        trial[o + n] = 0;
        if (gfx_text_w(g, trial, 1) > max_w) {
            s = before;
            if (cp == ' ' || cp == '\t') {
                while (*s == ' ' || *s == '\t') s++;
                break;
            }
            if (brk_s) {
                out[brk_o] = 0;
                s = brk_s;
                while (*s == ' ' || *s == '\t') s++;
            }
            break;
        }

        memcpy(out + o, before, n);
        o += n;
        out[o] = 0;
        if (cp == ' ' || cp == '\t') {
            brk_o = o - n; /* drop the space */
            brk_s = s;
        } else if (cp == 0x060C) { /* Arabic comma — keep on this line */
            brk_o = o;
            brk_s = s;
        }
    }
    return s;
}

static void draw_hadith_body(Gfx *g, int x, int y, int w, int h, const char *text, int *scroll) {
    int ar_h = 0;
    gfx_adir_cell_px(g, NULL, &ar_h);
    int lh = ar_h + 6;
    int vis = h / lh;
    if (vis < 1) vis = 1;

    int nlines = 0;
    if (text && text[0]) {
        const char *p = text;
        char line[512];
        while (*p) {
            p = hq_copy_line_px(g, p, line, sizeof(line), w);
            nlines++;
        }
    }
    int max_scroll = nlines > vis ? nlines - vis : 0;
    int sc = scroll ? ui_clamp(*scroll, 0, max_scroll) : 0;
    if (scroll) *scroll = sc;

    gfx_clip_set(g, x, y, w, h);
    if (!text || !text[0]) {
        gfx_clip_clear(g);
        return;
    }

    int dy = y - sc * lh;
    const char *p = text;
    for (int i = 0; i < nlines; i++) {
        char line[512];
        p = hq_copy_line_px(g, p, line, sizeof(line), w);
        if (dy + lh > y && dy < y + h)
            gfx_text_line(g, x, dy, w, line, g->colors.accent, 1);
        dy += lh;
    }
    gfx_clip_clear(g);
}

/* Compact prayer schedule: week title + header + 7×(date, times). English values. */
static void draw_prayers(App *app, int py) {
    Gfx *g = &app->gfx;
    const int pad = 10;
    const int panel_x = 16;
    const int panel_w = PP_W - 32;
    gfx_panel(g, panel_x, py, panel_w, UI_CONTENT_H);

    int ar = app->settings.hijri_arabic;
    int saved_scale = g->font_scale, saved_en = g->en_px, saved_ar = g->ar_px;

    int body_en = saved_en > 10 ? saved_en - 2 : saved_en;
    if (body_en < 8) body_en = 8;
    int hdr_en = body_en > 8 ? body_en - 2 : body_en;
    if (hdr_en < 6) hdr_en = 6;
    int hdr_ar = saved_ar > 16 ? saved_ar - 6 : saved_ar;
    if (hdr_ar < 12) hdr_ar = 12;

    const int cols = 5;
    const char *hdrs[5] = {
        pray_label_fajr(ar), pray_label_sunrise(ar), pray_label_dhuhr(ar),
        pray_label_maghrib(ar), pray_label_midnight(ar)
    };
    int table_x = panel_x + pad;
    int table_w = panel_w - pad * 2;
    int col_w = table_w / cols;
    int y = py + 6;

    /* Top-center: ISO week of the anchor day. */
    int week = 1, wyear = S.pr_anchor.y, wtotal = 52;
    pr_iso_week(S.pr_anchor.y, S.pr_anchor.m, S.pr_anchor.d, &week, &wyear, &wtotal);
    char wtitle[40];
    snprintf(wtitle, sizeof(wtitle), "Week %d/%d - %d AD", week, wtotal, wyear);
    gfx_set_fonts(g, 4, body_en, saved_ar);
    int title_lh = gfx_line_h(g);
    gfx_text_centered(g, PP_W / 2, y, wtitle, g->colors.accent, 1);
    y += title_lh + 6;

    gfx_set_fonts(g, 4, hdr_en, hdr_ar);
    int hdr_lh = gfx_line_h(g);
    for (int i = 0; i < cols; i++) {
        int vis = ar ? (cols - 1 - i) : i;
        int cell_x = table_x + vis * col_w;
        int tw = gfx_text_w(g, hdrs[i], 1);
        if (tw <= col_w - 2)
            gfx_text_centered(g, cell_x + col_w / 2, y, hdrs[i], g->colors.dim, 1);
        else
            gfx_text_clipped(g, cell_x + 1, y, col_w - 2, hdrs[i], g->colors.dim, 1);
    }
    y += hdr_lh + 4;
    gfx_hline(g, table_x, y, table_w, g->colors.border);
    y += 4;

    gfx_set_fonts(g, 4, body_en, saved_ar);
    int body_lh = gfx_line_h(g);
    int row_h = body_lh * 2 + 6;
    int list_top = y;
    int list_h = (py + UI_CONTENT_H) - list_top - 6;
    if (list_h < row_h) list_h = row_h;
    int vis_rows = list_h / row_h;
    if (vis_rows < 1) vis_rows = 1;
    S.pr_scroll_max = PRAY_WEEK_N > vis_rows ? PRAY_WEEK_N - vis_rows : 0;
    S.pr_scroll = ui_clamp(S.pr_scroll, 0, S.pr_scroll_max);

    DateYMD today = date_today();
    gfx_clip_set(g, table_x - 2, list_top, table_w + 4, list_h);

    for (int di = 0; di < PRAY_WEEK_N; di++) {
        int row_y = list_top + (di - S.pr_scroll) * row_h;
        if (row_y + row_h <= list_top || row_y >= list_top + list_h) continue;

        long j = date_to_jdn(S.pr_anchor.y, S.pr_anchor.m, S.pr_anchor.d) + di;
        int gy, gm, gd;
        date_from_jdn(j, &gy, &gm, &gd);
        int wd = date_weekday(gy, gm, gd);
        bool is_today = (gy == today.y && gm == today.m && gd == today.d);

        if (is_today) {
            gfx_fill(g, table_x - 2, row_y - 1, table_w + 4, row_h - 1, g->colors.bg);
            gfx_rect(g, table_x - 2, row_y - 1, table_w + 4, row_h - 1, g->colors.border);
        }

        /* Line 1: weekday + Gregorian date (always English). */
        char dline[48];
        snprintf(dline, sizeof(dline), "%s  %s %d, %d",
                 date_weekday_name(wd), date_month_name(gm), gd, gy);
        gfx_text(g, table_x + 2, row_y, dline,
                 is_today ? g->colors.accent : g->colors.text, 1);

        /* Line 2: five prayer times (English digits). */
        PrayTimes pt;
        double tz = pray_effective_tz(&app->settings, gy, gm, gd);
        bool ok = pray_times_compute(&pt, gy, gm, gd,
                                     app->settings.latitude, app->settings.longitude, tz);
        int mins[5] = { 0, 0, 0, 0, 0 };
        if (ok) {
            mins[0] = pt.fajr; mins[1] = pt.sunrise; mins[2] = pt.dhuhr;
            mins[3] = pt.maghrib; mins[4] = pt.midnight;
        }
        int ty = row_y + body_lh + 2;
        for (int i = 0; i < cols; i++) {
            int vis = ar ? (cols - 1 - i) : i;
            int cell_x = table_x + vis * col_w;
            char hm[16];
            if (ok) pray_format_hm(hm, sizeof(hm), mins[i], 0);
            else snprintf(hm, sizeof(hm), "--:--");
            int tw = gfx_text_w(g, hm, 1);
            if (tw <= col_w - 2)
                gfx_text_centered(g, cell_x + col_w / 2, ty, hm, g->colors.text, 1);
            else
                gfx_text_clipped(g, cell_x + 1, ty, col_w - 2, hm, g->colors.text, 1);
        }
    }
    gfx_clip_clear(g);
    gfx_set_fonts(g, saved_scale, saved_en, saved_ar);

    if (S.pr_jump) {
        gfx_fill(g, 120, 160, 400, 120, g->colors.panel);
        gfx_rect(g, 120, 160, 400, 120, g->colors.accent);
        gfx_text_centered(g, PP_W / 2, 175, "JUMP TO DATE", g->colors.accent, 1);
        char yb[16], mb[16], db[16];
        snprintf(yb, sizeof(yb), "%04d", S.pr_jy);
        snprintf(mb, sizeof(mb), "%02d", S.pr_jm);
        snprintf(db, sizeof(db), "%02d", S.pr_jd);
        gfx_text(g, 180, 210, yb, S.pr_jump_field == 0 ? g->colors.accent : g->colors.text, 2);
        gfx_text(g, 280, 210, mb, S.pr_jump_field == 1 ? g->colors.accent : g->colors.text, 2);
        gfx_text(g, 360, 210, db, S.pr_jump_field == 2 ? g->colors.accent : g->colors.text, 2);
        gfx_text_centered(g, PP_W / 2, 250, "A:GO  B:CANCEL", g->colors.dim, 1);
    }
}

static void draw_hadiths(Gfx *g, int py) {
    const int pad = 16;
    const int panel_x = 24;
    const int panel_w = PP_W - 48;
    gfx_panel(g, panel_x, py, panel_w, UI_CONTENT_H);

    int n = hq_filtered_count();
    if (n <= 0) {
        gfx_text(g, panel_x + pad, py + 20, "No hadiths.", g->colors.dim, 1);
        return;
    }
    if (S.hq_idx >= n) S.hq_idx = n - 1;

    const char *sp = NULL, *tx = NULL;
    hq_get_filtered(S.hq_idx, &sp, &tx);

    int hy = py + 12;
    /* Left: hadith index. Right: Adir ＜الكل|إمام＞ filter chip. */
    char pos[24];
    snprintf(pos, sizeof(pos), "%d / %d", S.hq_idx + 1, n);
    gfx_text(g, panel_x + pad, hy, pos, g->colors.dim, 1);
    int left_w = gfx_text_w(g, pos, 1) + 12;

    const char *chip_name = (S.hq_filter <= 0) ? "الكل" : hadith_speaker_at(S.hq_filter - 1);
    char chip[320];
    hq_filter_chip(chip, sizeof(chip), chip_name);
    int box_x = panel_x + pad + left_w;
    int box_w = panel_w - pad * 2 - left_w;
    if (box_w < 48) box_w = 48;
    gfx_text_line(g, box_x, hy, box_w, chip, g->colors.accent, 1);

    /* Under الكل, show which imam said this hadith (right-aligned Adir). */
    int ar_h = 0;
    gfx_adir_cell_px(g, NULL, &ar_h);
    int by = hy + ar_h + 8;
    if (S.hq_filter <= 0) {
        gfx_text_line(g, panel_x + pad, by, panel_w - pad * 2,
                      sp && sp[0] ? sp : "", g->colors.accent, 1);
        by += ar_h + 10;
    }

    /* Quote body — full container width; wrap only when Adir pixels overflow. */
    int bh = UI_CONTENT_H - (by - py) - 12;
    if (bh < ar_h + 16) bh = ar_h + 16;
    int bx = panel_x + pad;
    int bw = panel_w - pad * 2;
    gfx_fill(g, bx, by, bw, bh, g->colors.bg);
    gfx_rect(g, bx, by, bw, bh, g->colors.border);
    draw_hadith_body(g, bx + 6, by + 8, bw - 12, bh - 16,
                     tx && tx[0] ? tx : "", &S.hq_scroll);
}

static void draw_robco(Gfx *g, int py) {
    const int cols = 2;
    const int per = (ROBCO_WORDS + cols - 1) / cols;
    const int panel_x = 16;
    const int panel_w = PP_W - 32;
    const int pad = 20;
    const int hdr_h = 54;
    const int foot_h = 34;
    int text_h = gfx_line_h(g);

    gfx_panel(g, panel_x, py, panel_w, UI_CONTENT_H);
    gfx_text(g, panel_x + pad, py + 12, "ROBCO INDUSTRIES (TM) TERMLINK", g->colors.accent, 1);
    char tries[32];
    snprintf(tries, sizeof(tries), "ATTEMPTS REMAINING: %d", S.rob_tries);
    gfx_text(g, panel_x + pad, py + 32, tries, g->colors.dim, 1);

    int list_x = panel_x + pad;
    int list_w = panel_w - pad * 2;
    int list_top = py + hdr_h;
    int list_h = UI_CONTENT_H - hdr_h - foot_h;
    int col_w = list_w / cols;
    int row_h = list_h / per;

    for (int i = 0; i < ROBCO_WORDS; i++) {
        int col = i / per, row = i % per;
        int cell_x = list_x + col * col_w;
        int cell_y = list_top + row * row_h;
        int text_x = cell_x + 10;
        int text_w = col_w - 20;
        bool has_lik = S.rob_likeness[i] >= 0;
        /* Two-line stack when scored; keep vertically centered in the cell. */
        int block_h = has_lik ? (text_h + text_h) : text_h;
        int y = cell_y + (row_h - block_h) / 2;
        char left[32];
        unsigned hex = 0xF000 + (unsigned)(i * 7);
        snprintf(left, sizeof(left), "0x%04X  %s", hex, S.rob_words[i]);
        Uint32 colc = (i == S.rob_sel) ? g->colors.accent : g->colors.text;
        if (i == S.rob_sel) {
            gfx_fill(g, cell_x + 2, cell_y + 2, col_w - 10, row_h - 4, g->colors.panel);
            gfx_rect(g, cell_x + 2, cell_y + 2, col_w - 10, row_h - 4, g->colors.border);
        }
        gfx_text_clipped(g, text_x, y, text_w, left, colc, 1);
        if (has_lik) {
            char lik[16];
            snprintf(lik, sizeof(lik), "%d/5", S.rob_likeness[i]);
            /* Indent under the word (skip "0xXXXX  ") using body metrics. */
            int word_x = text_x + gfx_text_w(g, "0x0000  ", 1);
            int saved_scale = g->font_scale, saved_en = g->en_px, saved_ar = g->ar_px;
            int sm = saved_en >= 12 ? saved_en - 3 : (saved_en > 6 ? saved_en - 2 : saved_en);
            if (sm < 6) sm = 6;
            gfx_set_fonts(g, 4, sm, saved_ar);
            gfx_text(g, word_x, y + text_h, lik, g->colors.dim, 1);
            gfx_set_fonts(g, saved_scale, saved_en, saved_ar);
        }
    }

    const char *msg = NULL;
    if (S.rob_won) msg = "ACCESS GRANTED";
    else if (S.rob_lost) msg = "TERMINAL LOCKED - Y:RESET";
    if (msg) gfx_text_centered(g, PP_W / 2, py + UI_CONTENT_H - 24, msg, g->colors.accent, 1);
}

static void draw_snake(Gfx *g, int py) {
    int cell = 20;
    int gw = SN_W * cell, gh = SN_H * cell;
    int ox = (PP_W - gw) / 2, oy = py + 8;
    gfx_panel(g, ox - 8, oy - 8, gw + 16, gh + 40);
    gfx_rect(g, ox, oy, gw, gh, g->colors.border);

    char sc[32];
    snprintf(sc, sizeof(sc), "SCORE %d", S.sn_score);
    gfx_text(g, ox, oy + gh + 10, sc, g->colors.dim, 1);

    for (int i = 0; i < S.sn_len; i++) {
        int x = ox + S.sn_x[i] * cell, y = oy + S.sn_y[i] * cell;
        gfx_fill(g, x + 1, y + 1, cell - 2, cell - 2,
                 i == 0 ? g->colors.accent : g->colors.text);
    }
    gfx_fill(g, ox + S.sn_fx * cell + 3, oy + S.sn_fy * cell + 3, cell - 6, cell - 6, g->colors.accent);

    if (S.sn_dead)
        gfx_text_centered(g, PP_W / 2, oy + gh / 2, "GAME OVER — Y:RESET", g->colors.accent, 1);
    else if (S.sn_paused)
        gfx_text_centered(g, PP_W / 2, oy + gh / 2, "PAUSED", g->colors.accent, 1);
}

static void draw_2048(App *app, int py) {
    Gfx *g = &app->gfx;
    int cell = 72, gap = 8;
    int gw = G2048_N * cell + (G2048_N + 1) * gap;
    int ox = (PP_W - gw) / 2, oy = py + 28;
    gfx_panel(g, ox - 12, py + 8, gw + 24, gw + 60);

    char sc[48], best[40];
    snprintf(sc, sizeof(sc), "SCORE %d", S.g48_score);
    snprintf(best, sizeof(best), "BEST %d", app->settings.highscore_2048);
    gfx_text(g, ox, py + 14, sc, g->colors.accent, 1);
    int bw = gfx_text_w(g, best, 1);
    gfx_text(g, ox + gw - bw, py + 14, best, g->colors.dim, 1);

    int saved_scale = g->font_scale, saved_en = g->en_px, saved_ar = g->ar_px;
    for (int r = 0; r < G2048_N; r++) {
        for (int c = 0; c < G2048_N; c++) {
            int x = ox + gap + c * (cell + gap);
            int y = oy + gap + r * (cell + gap);
            gfx_rect(g, x, y, cell, cell, g->colors.dim);
            if (!S.g48[r][c]) continue;
            char n[8];
            snprintf(n, sizeof(n), "%d", S.g48[r][c]);
            /* Fixed tile size so SYS font doesn't shrink/swell board digits. */
            int digits = (int)strlen(n);
            int en = (digits >= 5) ? 12 : (digits >= 4) ? 16 : 20;
            gfx_set_fonts(g, 4, en, saved_ar);
            int th = gfx_line_h(g);
            gfx_text_centered(g, x + cell / 2, y + (cell - th) / 2, n, g->colors.accent, 1);
        }
    }
    gfx_set_fonts(g, saved_scale, saved_en, saved_ar);
    if (S.g48_over)
        gfx_text_centered(g, PP_W / 2, oy + gw + 8, "GAME OVER — Y:RESET", g->colors.accent, 1);
}

static void draw_morse(Gfx *g, int py) {
    gfx_panel(g, 40, py, PP_W - 80, UI_CONTENT_H);
    gfx_text(g, 56, py + 12, S.morse_enc ? "MODE: ENCODE (text → morse)" : "MODE: DECODE (morse → text)",
             g->colors.accent, 1);
    gfx_text(g, 56, py + 40, "INPUT", g->colors.dim, 1);
    gfx_fill(g, 56, py + 58, PP_W - 120, 60, g->colors.bg);
    gfx_rect(g, 56, py + 58, PP_W - 120, 60, g->colors.border);
    gfx_text_clipped(g, 64, py + 70, PP_W - 140,
                     S.morse_in[0] ? S.morse_in : (S.morse_enc ? "(A to type text)" : "(A to type . - /)"),
                     S.morse_in[0] ? g->colors.text : g->colors.dim, 1);

    gfx_text(g, 56, py + 140, "OUTPUT", g->colors.dim, 1);
    gfx_fill(g, 56, py + 158, PP_W - 120, 120, g->colors.bg);
    gfx_rect(g, 56, py + 158, PP_W - 120, 120, g->colors.border);
    if (S.morse_out[0])
        ui_draw_text_body(g, 64, py + 166, PP_W - 140, 100, S.morse_out, -1, NULL);
    else
        gfx_text(g, 64, py + 178, "(empty)", g->colors.dim, 1);
}

static void draw(App *app) {
    Gfx *g = &app->gfx;
    /* If Hijri was turned off while inside a gated child, bounce to menu. */
    if ((S.mode == PLAY_PRAYERS || S.mode == PLAY_HADITHS) && !app->settings.hijri_enabled)
        S.mode = PLAY_MENU;

    const char *sub = "PLAY";
    if (S.mode == PLAY_ROBCO) sub = "PLAY // ROBCO";
    else if (S.mode == PLAY_SNAKE) sub = "PLAY // SNAKE";
    else if (S.mode == PLAY_2048) sub = "PLAY // 2048";
    else if (S.mode == PLAY_PRAYERS) sub = "PLAY // PRAYERS";
    else if (S.mode == PLAY_HADITHS) sub = "PLAY // HADITHS";
    else if (S.mode == PLAY_CALC) sub = "PLAY // CALC";
    else if (S.mode == PLAY_MORSE) sub = "PLAY // MORSE";

    char title[48];
    snprintf(title, sizeof(title), "POCKETPIP // %s", sub);
    ui_draw_chrome(g, title, app->tab, app->status_clock, hints_for_mode());

    int py = UI_CONTENT_Y;
    switch (S.mode) {
    case PLAY_MENU:    draw_menu(g, app, py); break;
    case PLAY_ROBCO:   draw_robco(g, py); break;
    case PLAY_SNAKE:   draw_snake(g, py); break;
    case PLAY_2048:    draw_2048(app, py); break;
    case PLAY_PRAYERS: draw_prayers(app, py); break;
    case PLAY_HADITHS: draw_hadiths(g, py); break;
    case PLAY_CALC:    calc_draw(g, py); break;
    case PLAY_MORSE:   draw_morse(g, py); break;
    }
}

bool screen_play_needs_anim(void) {
    return S.mode == PLAY_SNAKE && !S.sn_dead && !S.sn_paused;
}

void screen_play_register(ScreenFns *s) {
    s->enter = enter;
    s->leave = leave;
    s->update = update;
    s->draw = draw;
} /* ScreenFns vtable */
