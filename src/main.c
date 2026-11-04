#include "core/app.h"

/* Avoid SDL1 SDLmain / WinMain on modern MinGW (UCRT __iob mismatch) */
#ifdef main
#undef main
#endif

int main(int argc, char **argv) {
    App app;
    const char *argv0 = (argc > 0) ? argv[0] : ".";
    if (!app_init(&app, argv0)) {
        fprintf(stderr, "PocketPip failed to start\n");
        return 1;
    }
    app_run(&app);
    app_shutdown(&app);
    return 0;
}
