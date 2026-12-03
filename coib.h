#ifndef COIB_H_
#define COIB_H_

#ifndef COIB_CC
#define COIB_CC "cc"
#endif

#define COIB_DIR             ".coib"
#define COIB_BUILD_BIN       COIB_DIR "/build"
#define COIB_LAUNCHER_SRC    COIB_DIR "/launcher.c"
#define COIB_BOOTSTRAP_FILE  COIB_DIR "/bootstrap_path"

#ifndef COIB_LAUNCHER_NAME
#define COIB_LAUNCHER_NAME    "coib"
#endif

//exit code to tell the launcher that user script need to be rebuilt before trying again
#define COIB_EXIT_REBUILD    77

/* Makes sure that __FILE__ is the user's build script, not coib.h. */
#define coib_begin(argc, argv) coib__begin((argc), (argv), __FILE__)
void coib__begin(int argc, char **argv, const char *script_path)

#endif /* COIB_H_ */

#define COIB_IMPLEMENTATION // tmp for syntax hightlight
#if defined(COIB_IMPLEMENTATION) && !defined(COIB_LIBRARY_DONE_)
#define COIB_LIBRARY_DONE_

void coib__begin(int argc, char **argv, const char *script_path)
{
    (void)argc; (void)argv; (void)script_path;
    /* Parts 2 and 3 */
}

#endif /* library section */

#if defined(COIB_LAUNCHER) && !defined(COIB_LAUNCHER_DONE_)
#define COIB_LAUNCHER_DONE_

int main(int argc, char **argv)
{

    coib__remove_initial_bootstrap();
    if (coib__mkdir(COIB_DIR) != 0) return 1;

    //BUILD USER PROJECT: check that COIB_BUILD_BIN exists, if not compile it
    if(!coib__platform_file_exists(COIB_BUILD_BIN)){
      coib__begin(argc, argv);
      return 0;
    }

    int retcode = 0;
    int guard = 1;
    for(;;){
      retcode = coib__run(COIB_BUILD_BIN);
      if(retcode != COIB_EXIT_REBUILD) return retcode; // add some log messages according to rcode 
      if(guard && retcode == COIB_EXIT_REBUILD) {
        guard = 0;
        // rebuild userscript and rerun 
        retcode = coib__run(COIB_CC, ??);
        if(retcode != 0) return; 
      }
    }























    //



    return 1;
}

#endif /* COIB_LAUNCHER */




