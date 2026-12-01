#ifndef COIB_H_
#define COIB_H_

#ifndef COIB_CC
#define COIB_CC "cc"
#endif

#define COIB_DIR             ".coib"
#define COIB_BUILD_BIN       COIB_DIR "/build"
#define COIB_LAUNCHER_SRC    COIB_DIR "/launcher.c"
#define COIB_BOOTSTRAP_FILE  COIB_DIR "/bootstrap_path"
#define COIB_LAUNCHER_BIN    "coib"
#define COIB_SELF_ENV        "COIB_SELF"
#define COIB_EXIT_REBUILD    77

/* Makes sure that __FILE__ is the user's build script, not coib.h. */
#define coib_begin(argc, argv) coib__begin((argc), (argv), __FILE__)
void coib__begin(int argc, char **argv, const char *script_path);

#endif /* COIB_H_ */


#if defined(COIB_LAUNCHER) && !defined(COIB_LAUNCHER_DONE_)
#define COIB_LAUNCHER_DONE_

int main(int argc, char **argv)
{
    (void)argc; (void)argv;
    /* Part 1 — start here */
    return 1;
}

#endif /* COIB_LAUNCHER */




