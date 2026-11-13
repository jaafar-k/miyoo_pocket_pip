/*
 * screen_play.c — Mini-games hub (ROBCO, Snake, 2048).
 *
 * Utilities (Prayers, Hadiths, Calc, Morse) live on the UTIL tab.
 */
#include "../core/app.h"
#include "../core/ui.h"

/* Which "child page" is visible. Menu entries map to these via menu_build(). */
enum {
    PLAY_MENU = 0,
    PLAY_ROBCO,
    PLAY_SNAKE,
    PLAY_2048
};

enum {
    MENU_MAX = 3,
    ROBCO_WORDS = 12,    /* candidates shown on the ROBCO terminal */
    ROBCO_TRIES = 4      /* wrong guesses allowed before lockout */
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

} S;

/* Rebuild PLAY games menu. */
static int menu_build(const App *app) {
    (void)app;
    int n = 0;
    S.menu[n++] = (PlayMenuEntry){ "ROBCO LOCK", PLAY_ROBCO };
    S.menu[n++] = (PlayMenuEntry){ "SNAKE", PLAY_SNAKE };
    S.menu[n++] = (PlayMenuEntry){ "2048", PLAY_2048 };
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

/* Tab focused: seed RNG once per process, always land on the menu. */
static void enter(App *app) {
    static bool seeded;
    if (!seeded) { srand((unsigned)time(NULL)); seeded = true; }
    memset(&S, 0, sizeof(S));
    S.mode = PLAY_MENU;
    S.menu_sel = 0;
    menu_build(app);
}

static void leave(App *app) {
    (void)app;
}

/* Enter a child game. `mode` is a PLAY_* value (not a menu index). */
static void start_mode(App *app, int mode) {
    (void)app;
    S.mode = mode;
    if (mode == PLAY_ROBCO) robco_start();
    else if (mode == PLAY_SNAKE) snake_start();
    else if (mode == PLAY_2048) g48_start();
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

/* Dispatch by mode — like a nested <Routes> under the Play tab. */
static void update(App *app, Uint32 dt) {
    switch (S.mode) {
    case PLAY_MENU:  update_menu(app); break;
    case PLAY_ROBCO: update_robco(app); break;
    case PLAY_SNAKE: update_snake(app, dt); break;
    case PLAY_2048:  update_2048(app); break;
    }
}

static const char *hints_for_mode(void) {
    switch (S.mode) {
    case PLAY_ROBCO: return "D-PAD:WORD  A:ENTRY  Y:RESET  B:BACK";
    case PLAY_SNAKE: return "D-PAD:MOVE  A:PAUSE  Y:RESET  B:BACK";
    case PLAY_2048:  return "D-PAD:SLIDE  Y:RESET  B:BACK";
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

static void draw(App *app) {
    Gfx *g = &app->gfx;

    const char *sub = "PLAY";
    if (S.mode == PLAY_ROBCO) sub = "PLAY // ROBCO";
    else if (S.mode == PLAY_SNAKE) sub = "PLAY // SNAKE";
    else if (S.mode == PLAY_2048) sub = "PLAY // 2048";

    char title[48];
    snprintf(title, sizeof(title), "POCKETPIP // %s", sub);
    ui_draw_chrome(g, title, app->tab, app->status_clock, hints_for_mode());

    int py = UI_CONTENT_Y;
    switch (S.mode) {
    case PLAY_MENU:  draw_menu(g, app, py); break;
    case PLAY_ROBCO: draw_robco(g, py); break;
    case PLAY_SNAKE: draw_snake(g, py); break;
    case PLAY_2048:  draw_2048(app, py); break;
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
