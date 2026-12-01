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

#ifdef COIB_LAUNCHER

#endif
