#ifndef COIB_H_
#define COIB_H_

#ifndef COIB_CC
#define COIB_CC "cc"
#endif

#ifndef COIB_LAUNCHER_NAME
#define COIB_LAUNCHER_NAME    "coib"
#endif

#define COIB_DIR             ".coib"
#define COIB_USER_DEPS_FILE COIB_DIR "/builder.d" 
#define COIB_USER_BIN    COIB_DIR "/builder"
#define COIB_LAUNCHER_SRC    COIB_DIR "/launcher.c"
#define COIB_INITIAL_BOOSTRAP_LOCATION COIB_DIR "/IBL"

//exit code to tell the launcher that user script need to be rebuilt before trying again
#define COIB_EXIT_REBUILD    77
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <errno.h>

//let user call COIB_INIT(argv, argc) instead of having to pass his current script inital_binary_name
//script path is used by launcher to recompile userscript when outdated
#define COIB_INIT(argc, argv) coib__init((argv), (argc), __FILE__)

int coib__init(char** argv, int argc, char* user_script_path);

int coib__generate_launcher();
int coib__file_exists(char* path);
int coib__mkdir(char* path);
int coib__remove_file(char* path);
int coib__read_file(char* path, char* buf, size_t n);
#endif /* COIB_H_ */

#define COIB_IMPLEMENTATION

#if defined(COIB_IMPLEMENTATION) || defined(COIB_LAUNCHER)

#define COIB_PRC_OK 1
#define COIB_PRC_ERROR 0

#define COIB_RUN(bin, ...) coib__run(bin, (char*[]){bin, __VA_ARGS__, NULL})

#define COIB_CC_MMD "-MMD" 
#define COIB_CC_MF  "-MF" 


int coib__run(char* bin, char* arr[]) {
  printf("Creating another process using fork()...\n");

   pid_t child_pid = fork();

   if(child_pid == -1){
    printf("ERROR: Failed to create child process");
    return COIB_PRC_ERROR;
  }
   if(child_pid == 0) {
    printf("\texecvp: %s", bin);
    int i = 0;
    for (;;) {
      if  (arr == NULL || arr[i] == NULL) break;
      printf(" %s ", arr[i]);
      i++;
    }
    printf("\n");
  
    int status = execvp(bin, arr);
    perror("execvp");
    return status;
   }
   else {
     int status;
    waitpid(child_pid, &status, 0);
    printf("Child process terminated with status %d.\n", WEXITSTATUS(status));
    if(!(WIFEXITED(status) && WEXITSTATUS(status) == 0)){
        printf("ERROR: child process aborted!\n");
    }
    return status;
   }
  
}

int coib__mkdir(char* path){
    if (mkdir(path, 0755) == 0 || errno == EEXIST) return COIB_PRC_OK;
    perror(path);
    return COIB_PRC_ERROR;
}

int coib__write_file(char* path, char* text){
    printf("attempt to create file with %s\n", path);
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); return COIB_PRC_ERROR; }
    int ok = fputs(text, f) >= 0;
    if (fclose(f) != 0) ok = 0;
    if (!ok) perror(path);
    return ok ? COIB_PRC_OK : COIB_PRC_ERROR;
}
int coib__file_exists(char* path){

  printf("Checking file exists %s \n", path);
  return access(path, F_OK) == 0 ? COIB_PRC_OK : COIB_PRC_ERROR;
}

int coib__read_file(char* path, char* buf, size_t n){
  printf("trying to open and read %s\n", path);
  FILE* file = fopen(path, "rb");
  if(!file) return COIB_PRC_ERROR;

  printf("open succeed, trying to read %s\n", path);
  int count = fread(buf, sizeof(char), n, file);
  buf[count] = '\0';
  printf("read succeed %d bytes, buf: %s\n",count, buf);
  return COIB_PRC_OK;
}

int coib__remove_file(char* path){
  printf("trying to remove: %s\n", path);
  if (unlink(path) == 0 || errno == ENOENT) return COIB_PRC_OK;
  return COIB_PRC_ERROR;
}

#endif

// #define COIB_IMPLEMENTATION
#ifdef COIB_IMPLEMENTATION

int coib__generate_launcher(char* inital_binary_name, char* user_script_path) {
  printf("generating launcher...\n");
  
  if(coib__mkdir(COIB_DIR) != COIB_PRC_OK) return COIB_PRC_ERROR;

  char buf[2048];
  char* content = "#define COIB_LAUNCHER\n#define COIB_USER_SRC \"%s\"\n#define COIB_HEADER \"%s\"\n#include COIB_HEADER";
  int size = snprintf(buf, sizeof(buf), content, user_script_path,__FILE__);
  printf("buf:%s\n", buf);
  if(coib__write_file(".coib/.gitignore", "*") != COIB_PRC_OK) return COIB_PRC_ERROR;
  if(coib__write_file(COIB_LAUNCHER_SRC, buf) != COIB_PRC_OK) return COIB_PRC_ERROR;
  if(coib__write_file(COIB_INITIAL_BOOSTRAP_LOCATION, inital_binary_name) != COIB_PRC_OK) return COIB_PRC_ERROR;
  return COIB_PRC_OK;
}

int coib__init(char** argv, int argc, char* user_script_path){
  
  if(argc <= 0) return COIB_PRC_ERROR;
  
  //check if launcher exists
  if(!coib__file_exists(COIB_LAUNCHER_NAME)) {
      int rc = coib__generate_launcher(argv[0], user_script_path);
      if(rc != COIB_PRC_OK) return COIB_PRC_ERROR;
      // printf("argc: %d\n", argc);
      int retcode = COIB_RUN(COIB_CC, COIB_LAUNCHER_SRC,"-I.", "-o",COIB_LAUNCHER_NAME);
      return retcode;
  }
  printf("WARNING: Build hasn't been launched by <%s>, no rebuild of the build tool will occur.\nYour project might be compiled against an outdated version of your build script.\nRe-run using the launcher <%s> to ensure everything is the latest version.\n", COIB_LAUNCHER_NAME , COIB_LAUNCHER_NAME);

  return 0;

}

#endif
// #define COIB_LAUNCHER
#ifdef COIB_LAUNCHER

int coib__remove_inital_bootstrap(){
  if(coib__file_exists(COIB_INITIAL_BOOSTRAP_LOCATION) != COIB_PRC_OK) return COIB_PRC_OK; // nothing to delete

  char buf[2048];
  if(coib__read_file(COIB_INITIAL_BOOSTRAP_LOCATION, buf, sizeof(buf)) != COIB_PRC_OK ) return COIB_PRC_ERROR;
  if(coib__remove_file(buf) != COIB_PRC_OK) return COIB_PRC_ERROR;
  return coib__remove_file(COIB_INITIAL_BOOSTRAP_LOCATION);
}

int coib__compile_user_builder(){

    int retcode = COIB_RUN(COIB_CC, COIB_USER_SRC, "-o", COIB_USER_BIN,COIB_CC_MMD ,COIB_CC_MF, COIB_USER_DEPS_FILE);
    return retcode;
}

int main(int agrc, char** argv){
  printf("Starting launcher!\n");
  //remove inital bootstraped binary
  if(coib__remove_inital_bootstrap() != COIB_PRC_OK) {
    printf("WARNING: Failed to remove inital bootstraped binary. skipping...\n");
  }
  
  //check that user_script has been built once in .coib/build it will act as reference
  if(coib__file_exists(COIB_USER_BIN) != COIB_PRC_OK) {
    if(coib__compile_user_builder() != 0) return COIB_PRC_ERROR;
  } else {
    //binary exist, check if its outdated
    // step 1 get binary last modified timestamp
    // step 2 check binary time against all deps mentioned in builder.d
    // step 3 if deps file does not exist fallback to check only COIB_USER_SRC & coib.h 
    time_t bin_mtime = coib__get_mtime_file(COIB_USER_BIN);
    if(coib__file_exists(COIB_USER_DEPS_FILE) == 0) {
      char buf[2048];
      coib__read_file(COIB_USER_DEPS_FILE, buf, sizeof(buf)-1);
      char *p = &buf;
      while(*p != '\0' && *p != EOF && *p != ':') ++p;
      while(*p != '\0' && *p != EOF && *p == ' ') ++p;
      char tmp[100];
      while(*p != '\0' && *p != EOF){
        while(*p != '\0' && *p != EOF && *p != ' ') tmp[p++] = *p;
        tmp[strlen(tmp)-1] = '\0';
        coib__get_mtime_file(tmp); //todo store in dyna of mtime
      }

      for(;;) //todo each mtime in dyna
      {
        if(bin_mtime < mtimes[x]) {
          coib__compile_user_builder();
          break;
        }
      }
    } else {
        src_mtime = coib__get_mtime_file(COIB_USER_SRC);
        header_mtime = coib__get_mtime_file(COIB_HEADER); 
        if(bin_mtime < src_mtime || bin_mtime < header_mtime){
          coib__compile_user_builder();
        }
    }
  }

  int retcode = COIB_RUN(COIB_USER_BIN, ""); //todo add arguments , argv[1..n]
  if(retcode == COIB_EXIT_REBUILD){
    if(coib__compile_user_builder() != 0){
      printf("ERROR: Failed to recompile <%s>.\n", COIB_USER_SRC);
      return COIB_PRC_ERROR;
    }
  }
  else if(retcode != 0) {
    printf("ERROR: Something went wrong when runing the compiled <%s>\n", COIB_USER_SRC);
    return COIB_PRC_ERROR;
  }
  printf("Succesfully ran <%s>\n", COIB_USER_BIN);
  return COIB_PRC_OK;
}


#endif

























