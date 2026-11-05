/*
 * PocketPip entry point.
 *
 * In web terms: this is like index.js that boots the app and hands off to the
 * framework. All real work lives in App (init → run loop → shutdown).
 */
#include "core/app.h"

/* Avoid SDL1 SDLmain / WinMain on modern MinGW (UCRT __iob mismatch).
 * SDL 1.2 sometimes #defines main → SDL_main; that path breaks with newer
 * Windows toolchains, so we force a plain C main(). */
#ifdef main
#undef main
#endif

int main(int argc, char **argv) {
    App app;
    /* argv[0] is the executable path — storage uses it to find data/ next to the binary. */
    const char *argv0 = (argc > 0) ? argv[0] : ".";
    if (!app_init(&app, argv0)) {
        fprintf(stderr, "PocketPip failed to start\n");
        return 1;
    }
    app_run(&app);       /* blocks until Menu / window close */
    app_shutdown(&app);  /* persist settings + tear down SDL */
    return 0;
}
