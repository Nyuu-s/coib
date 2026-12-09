//TODOS:
//1. refacotr coib_run using goto cleanup 
//2. defined but not used warning, make static function inline ??
//3. strict C99 
//4. Windows layer
//5. COIB_FLAGS when compiling bootstrap / launcher 

#ifndef COIB_H_
#define COIB_H_

#ifndef COIB_CC
#define COIB_CC "cc"
#endif

#ifndef COIB_LAUNCHER_NAME
#define COIB_LAUNCHER_NAME    "coib"
#endif

#define COIB_DIR             ".coibdir"
#define COIB_LAUNCHER_SRC    COIB_DIR "/launcher.c"
#define COIB_USER_BIN   COIB_DIR "/coib_bootstraped"
#define COIB_INITIAL_BOOSTRAP_LOCATION COIB_DIR "/IBL"
#define COIB_LAUNCHER_CONTENT_MAX_LENGTH (size_t)1024


//c std lib dependency
#include <stdlib.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>



typedef enum COIB_EXIT_REASON {
  COIB_SUBPROCESS_FINISHED,
  COIB_SUBPROCESS_KILLED,
  COIB_TOPPROCESS_FAILURE,
}COIB_EXIT_REASON;

typedef struct CoibSubprocessStatus{
  COIB_EXIT_REASON reason;
  uint32_t os;
} CoibSubprocessStatus;


//let user call COIB_INIT(argv, argc) instead of having to pass his current script inital_binary_name
//script path is used by launcher to recompile userscript when outdated
#define COIB_INIT(argc, argv) coib__init((argv), (argc), __FILE__)
#define COIB_RUN(bin, ...) coib__run(bin, (char* const[]){bin, __VA_ARGS__, NULL})

#define COIB_MSG_WARN "WARNING: "
#define COIB_MSG_ERROR "ERROR: "
#define COIB_MSG_INFO "INFO: "
#define COIB_MSG_DEBUG "DEBUG: "
#define COIB_LOG_DEBUG(...) do {if(coib__is_debug) printf(COIB_MSG_DEBUG __VA_ARGS__);} while(0)
#define COIB_LOG_WARN(...)  do {printf(COIB_MSG_WARN __VA_ARGS__);} while(0)
#define COIB_LOG_ERROR(...) do {fprintf(stderr, COIB_MSG_ERROR __VA_ARGS__);} while(0)
#define COIB_LOG_INFO(...)  do {printf(COIB_MSG_INFO __VA_ARGS__);} while(0)
#define COIB_LOG(...)  do {printf(__VA_ARGS__);} while(0)



int coib__init(char** argv, int argc, const char* user_script_path);

#endif /* COIB_H_ */

// #define COIB_IMPLEMENTATION

#if defined(COIB_IMPLEMENTATION) || defined(COIB_LAUNCHER)
//shared layer

static uint8_t coib__is_debug = 0;
static void coib__set_is_debug(){
  const char* env = getenv("COIB_DEBUG"); 
  coib__is_debug = (env != NULL && strcmp(env, "0") != 0);
}


//platform layer
#if defined(__unix__)

//c posix dependency
#include <unistd.h>
#include <fcntl.h> 
#include <sys/stat.h>
#include <sys/wait.h>
#include <libgen.h>

#define COIB_PRC_OK 1
#define COIB_PRC_ERROR 0

static CoibSubprocessStatus coib__run(const char* bin, char* const arr[]) {
  int status;
  int file_descs[2];
  CoibSubprocessStatus css;
  
  int ps = pipe(file_descs);
  if(ps == -1){
    css.reason = COIB_TOPPROCESS_FAILURE;
    css.os = errno;
    return css;
  }
  if(fcntl(file_descs[1], F_SETFD, FD_CLOEXEC) == -1){
    css.reason = COIB_TOPPROCESS_FAILURE;
    css.os = errno;
    close(file_descs[0]);
    close(file_descs[1]);
    return css;
  }

  if(coib__is_debug) {
    COIB_LOG_DEBUG("\texecvp: %s", bin);
    int i = 0;
    for (;;) {
      if  (arr == NULL || arr[i] == NULL) break;
        COIB_LOG(" %s ", arr[i]);
      i++;
    }
    COIB_LOG("\n");
  }
  pid_t child_pid = fork();
  if(child_pid == -1){
    int err =errno;
    COIB_LOG_ERROR("Failed to create child process\n");
    close(file_descs[0]);
    close(file_descs[1]);
    css.reason=COIB_TOPPROCESS_FAILURE;
    css.os = err;
    return css;
  }
  if(child_pid == 0) {
    close(file_descs[0]);

  
    status = execvp(bin, arr);
    int err = errno;
   if(write(file_descs[1], &err, sizeof(err) ) == -1){
     perror("Failed to write status back to parent process."); 
   }
    perror("execvp failed");
    _exit(127);
   }
   else {
     close(file_descs[1]);
     int err;
     int err_size = read(file_descs[0], &err, sizeof(err));
     if(err_size < 0) err = errno;
     close(file_descs[0]);
    if(waitpid(child_pid, &status, 0) == -1){
      err = errno;
      err_size = -1;
    }
    if(err_size != 0) {
      css.reason = COIB_TOPPROCESS_FAILURE;
      css.os = err;
      return css;
    }
    if(WIFEXITED(status)){
      css.reason = COIB_SUBPROCESS_FINISHED;
      css.os = WEXITSTATUS(status);
      COIB_LOG_DEBUG("Child process terminated with status %d.\n", WEXITSTATUS(status));
    }
    else if (WIFSIGNALED(status)){
      css.reason = COIB_SUBPROCESS_KILLED;
      // shell convention for signal interrupted process exit codes
      css.os = 128 + WTERMSIG(status); 
    }else{
      css.reason = COIB_TOPPROCESS_FAILURE;
      css.os = 1;
   }
   } 
  return css;
}

static uint8_t coib__basename(const char* path, char** out_name){
  if(path == NULL) return COIB_PRC_ERROR;
  uint8_t res = COIB_PRC_OK;
  char* copy = strdup(path);
  *out_name = basename(copy);
  if(strncmp(*out_name, "/", 1) == 0 || strncmp(*out_name, "..", 2) == 0 || strncmp(*out_name, ".", 1) == 0) res = COIB_PRC_ERROR;
  return res;


}

static uint8_t coib__mkdir(const char* path){
    if (mkdir(path, 0755) == 0 || errno == EEXIST ) return COIB_PRC_OK;
    perror(path);
    return COIB_PRC_ERROR;
}

static uint8_t coib__write_file(const char* path, const char* text){
    COIB_LOG_DEBUG("attempt to create file with %s\n", path);
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); return COIB_PRC_ERROR; }
    int ok = fputs(text, f) >= 0;
    if (fclose(f) != 0) ok = 0;
    if (!ok) perror(path);
    return ok ? COIB_PRC_OK : COIB_PRC_ERROR;
}

static uint8_t coib__path_exists(const char* path){
  uint8_t res = access(path, F_OK) == 0;
  COIB_LOG_DEBUG("Checking file exists %s: %s \n", path, res ? "true":"false" );
  return res ;
}

static uint8_t coib__read_file(const char* path, char* buf, size_t n){
  COIB_LOG_DEBUG("trying to open and read %s\n", path);
  FILE* file = fopen(path, "rb");
  if(!file) return COIB_PRC_ERROR;
  int count = fread(buf, sizeof(char), n-1, file);
  buf[count] = '\0';
  fclose(file);
  return COIB_PRC_OK;
}

static uint8_t coib__remove_file(const char* path){
  COIB_LOG_DEBUG("trying to remove: %s\n", path);
  if (unlink(path) == 0 || errno == ENOENT) return COIB_PRC_OK;
  return COIB_PRC_ERROR;
}

static uint8_t coib__get_mtime_file(const char* path, uint64_t* nanotime){
  struct stat st;
  COIB_LOG_DEBUG("retrieve mtime for: %s\n",path);
  if (stat(path, &st) == -1) { 
    perror("Failed to get mtime");
    return COIB_PRC_ERROR;
  }
  uint64_t res = (uint64_t)st.st_mtim.tv_sec;
  *nanotime = res * 1000000000 + st.st_mtim.tv_nsec;
  return COIB_PRC_OK;
}

#else 
#error "coib: platform not supported yet"
#endif // __unix__
#endif

// #define COIB_IMPLEMENTATION
#ifdef COIB_IMPLEMENTATION

static uint8_t coib__generate_launcher( const char* inital_binary_name, const char* user_script_path) {
  COIB_LOG_INFO("generating launcher...\n");
  
  if(coib__mkdir(COIB_DIR) != COIB_PRC_OK) return 1;

  char buf[COIB_LAUNCHER_CONTENT_MAX_LENGTH];
  char* content = "#define COIB_LAUNCHER\n#define COIB_USER_SRC \"%s\"\n#define COIB_HEADER \"%s\"\n#include COIB_HEADER";
  size_t size = snprintf(buf, sizeof(buf), content, user_script_path,__FILE__);
  if(size >= COIB_LAUNCHER_CONTENT_MAX_LENGTH) {
    COIB_LOG_ERROR("file content for %s needs at least %zu bytes but the buffer is %zu bytes\n", COIB_LAUNCHER_SRC, size+1, COIB_LAUNCHER_CONTENT_MAX_LENGTH);
    return 1;
  }
  if(coib__write_file( COIB_DIR "/.gitignore", "*") != COIB_PRC_OK) return 1;
  if(coib__write_file(COIB_LAUNCHER_SRC, buf) != COIB_PRC_OK) { COIB_LOG_ERROR("Failed to generate the launcher\n"); return 1;}
  if(coib__write_file(COIB_INITIAL_BOOSTRAP_LOCATION, inital_binary_name) != COIB_PRC_OK) return 1;
  return 0;
}

int coib__init(char** argv, int argc, const char* user_script_path){
  if(argc <= 0) return 1;
  coib__set_is_debug();
  char* base;
  if(coib__basename(argv[0], &base) != COIB_PRC_ERROR) {
    if(strcmp(base, COIB_LAUNCHER_NAME) == 0) {
      COIB_LOG_WARN("The bootstrap binary and the launcher must have different names!\n");
      COIB_LOG("\t--> cc <your scrip> -o <bootstrap>\n");
      COIB_LOG("\t--> ./<bootstrap> : generates <launcher> and deletes <bootstrap>\n");
      COIB_LOG("\tTherefor they can't share a name\n");
      exit(1);
    }

  }else {

    COIB_LOG_WARN("Couldn't retrieve basename of %s thus couldn't verify it isn't equal to %s\n", argv[0], COIB_LAUNCHER_NAME);
  }
  
  //is initial boostrap phase or should we run the rebuild checks ?
  if(!coib__path_exists(COIB_LAUNCHER_NAME)) {
      int rc = coib__generate_launcher(argv[0], user_script_path);
      if(rc != 0) exit(1);
      CoibSubprocessStatus css = COIB_RUN(COIB_CC, COIB_LAUNCHER_SRC,"-I.", "-o", COIB_LAUNCHER_NAME); 
     switch(css.reason){
       case COIB_SUBPROCESS_FINISHED: exit(css.os);
       default:   exit(1);
    } 
  }
  return 0;

}

#endif
// #define COIB_LAUNCHER
#ifdef COIB_LAUNCHER

static int coib__remove_inital_bootstrap(){
    if(coib__path_exists(COIB_DIR) == COIB_PRC_ERROR){
      COIB_LOG_WARN("Missing <%s> directory detected, recreating it.\n", COIB_DIR);
      coib__mkdir(COIB_DIR);
      return COIB_PRC_OK;
    }
  
  if(coib__path_exists(COIB_INITIAL_BOOSTRAP_LOCATION) != COIB_PRC_OK) return COIB_PRC_OK; // nothing to delete

  char buf[2048];
  if(coib__read_file(COIB_INITIAL_BOOSTRAP_LOCATION, buf, sizeof(buf)) != COIB_PRC_OK ) return COIB_PRC_ERROR;
  if(coib__remove_file(buf) != COIB_PRC_OK) return COIB_PRC_ERROR;
  return coib__remove_file(COIB_INITIAL_BOOSTRAP_LOCATION);
}

static int coib__compile_user_builder(){

    CoibSubprocessStatus css = COIB_RUN(COIB_CC, COIB_USER_SRC, "-o", COIB_USER_BIN);
    switch(css.reason){
      case COIB_SUBPROCESS_FINISHED:{
            if(css.os != 0){
            COIB_LOG_ERROR("Failed to compile user project!\n");
            exit(css.os);
          }
            break;
      }
      case COIB_SUBPROCESS_KILLED: {
          COIB_LOG_ERROR("Process terminated while attempting to compile user builder!\n");
          exit(1);
          break;
      }
      case COIB_TOPPROCESS_FAILURE: {
          COIB_LOG_ERROR("Something went wrong before attempting to compile user builder!\n");
          exit(1);
      }
      default: break;


    }
    
    return 0;
}

int main(int argc, char** argv){
  coib__set_is_debug();
  COIB_LOG_DEBUG("Starting launcher!\n");
  //remove inital bootstraped binary
  if(coib__remove_inital_bootstrap() != COIB_PRC_OK) {
    COIB_LOG_WARN("Failed to remove inital bootstraped binary. skipping...\n");
  }

  //coib_dir doesn't exists ?             --rebuild & launch
  //coib_dir exists, but user bin doesn't --rebuild & launch
  //all exists but are outdated           --rebuild & launch
  if(coib__path_exists(COIB_USER_BIN) == COIB_PRC_ERROR){
    
      coib__compile_user_builder();
  } else {
      uint64_t bin_mtime, src_mtime, header_mtime;
      uint8_t c1 = coib__get_mtime_file(COIB_USER_BIN, &bin_mtime);
      uint8_t c2 = coib__get_mtime_file(COIB_USER_SRC, &src_mtime);
      uint8_t c3 = coib__get_mtime_file(COIB_HEADER, &header_mtime); 
      if(c1 == COIB_PRC_ERROR || c2 == COIB_PRC_ERROR || c3 == COIB_PRC_ERROR) {
        COIB_LOG_ERROR("No mtime comparison possible, aborting..\n");
        exit(1);
      }
      if(bin_mtime < src_mtime || bin_mtime < header_mtime){
        coib__compile_user_builder(); 
      }
  }
  char** user_args = calloc(argc+1, sizeof(char*));
  if(user_args == NULL){
    COIB_LOG_ERROR("Failed to allocate user agrument array\n");
    exit(1);
  }

  user_args[0] = COIB_USER_BIN;

  int i=0;
  for(i=1; i<argc; ++i){
    user_args[i] = argv[i];
    COIB_LOG_DEBUG("arg%d <%s>\n" ,i, user_args[i]);
  }
  user_args[i] = NULL;


  CoibSubprocessStatus css = coib__run(COIB_USER_BIN, user_args); 
  switch(css.reason) {
    case COIB_SUBPROCESS_FINISHED:{
      COIB_LOG_DEBUG("Finished running <%s>. Ended with code: %u\n", COIB_USER_BIN, css.os );
      break;
    }
    case COIB_SUBPROCESS_KILLED:{
      COIB_LOG_WARN("Subprocess has been terminated by something\n");
      break;
    }
    default: {
      COIB_LOG_ERROR("Something went wrong before running <%s> in the subprocess\n", COIB_USER_SRC);
      return 1;
    }
  }
  return css.os;
}


#endif

























