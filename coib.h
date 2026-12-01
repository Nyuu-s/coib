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

#ifdef COIB_IMPLEMENTATION

#  ifndef COIB_SELF_REBUILD_DEPS
#    error "Define COIB_SELF_REBUILD_DEPS before including coib.h"
#  endif
static const char *coib__deps[] = { __FILE__, COIB_SELF_REBUILD_DEPS };

int coib__mtime(path, &out);
int coib__run(argv);.
int coib__mkdir(path);
int oib__setenv(name, value);



#endif



