#!/bin/sh
# Usage: ./test.sh path/to/coib.h
#
# Runs the scenarios in a temporary folder, in the order a user meets them:
#   [P1] bootstrap        first build of the user script makes the launcher
#   [P2] launcher         ./coib compiles and runs the user build binary
#   [P3] self-check       the user build binary notices it is out of date
# Each line prints PASS or FAIL. Later parts depend on earlier ones.

HEADER=$(realpath "${1:-coib.h}") || exit 1
CC=${CC:-cc}
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
cd "$WORK" || exit 1
cp "$HEADER" coib.h

pass=0; fail=0
check() { # check "name" <condition command...>
    name=$1; shift
    if "$@"; then echo "PASS  $name"; pass=$((pass+1))
    else          echo "FAIL  $name"; fail=$((fail+1)); fi
}
bump() { sleep 0.05; } # make the next write strictly newer

write_script() { # write_script VERSION [lines before the include]
    cat > user_file.c <<EOF
$2
#define COIB_IMPLEMENTATION
#include "coib.h"
int main(int argc, char **argv) {
    coib_begin(argc, argv);
    printf("SCRIPT v$1 argc=%d\n", argc);
    return argc > 1 ? atoi(argv[1]) : 0;
}
EOF
}

# =========================================================================
# [P1] bootstrap
# =========================================================================
write_script 1
$CC user_file.c -o coib 2>cc.log
check "[P1] user_file.c compiles"                test $? -eq 0
./coib > out.txt 2>&1;  rc=$?
check "[P1] refuses the launcher's own name"     test $rc -ne 0
check "[P1] ...and says why"                     grep -q "launcher" out.txt
check "[P1] ...and creates nothing"              test ! -e .coib/launcher.c
rm -f coib

$CC user_file.c -o first 2>>cc.log
./first > out.txt 2>&1; rc=$?
check "[P1] bootstrap exits 0"                   test $rc -eq 0
check "[P1] bootstrap writes .coib/launcher.c"   test -f .coib/launcher.c
check "[P1] launcher.c names the script"         grep -q 'COIB_SCRIPT "user_file.c"' .coib/launcher.c
check "[P1] bootstrap records its own path"      grep -q first .coib/bootstrap_path
check "[P1] bootstrap creates ./coib"            test -x coib
check "[P1] user code did not run"               sh -c "! grep -q 'SCRIPT v' out.txt"

# =========================================================================
# [P2] launcher
# =========================================================================
./coib > out.txt 2>&1;   rc=$?
check "[P2] first ./coib exits 0"                test $rc -eq 0
check "[P2] bootstrap binary removed"            test ! -e first
check "[P2] bootstrap_path removed"              test ! -e .coib/bootstrap_path
check "[P2] user build binary compiled"          test -x .coib/build
check "[P2] user build binary ran"               grep -q "SCRIPT v1" out.txt

./coib > out.txt 2>&1
check "[P2] no change: no recompile"             sh -c "! grep -q -- '-o .coib/build' out.txt"
check "[P2] no change: script ran"               grep -q "SCRIPT v1" out.txt

./coib 3 > out.txt 2>&1; rc=$?
check "[P2] exit code passed through (3)"        test $rc -eq 3
check "[P2] arguments passed through"            grep -q "argc=2" out.txt

rm .coib/build
bump; echo 'oops' >> user_file.c
./coib > out.txt 2>&1;   rc=$?
check "[P2] compile error: fails"                test $rc -ne 0
check "[P2] compile error: nothing ran"          sh -c "! grep -q 'SCRIPT v' out.txt"
bump; write_script 1
./coib > /dev/null 2>&1

# Ctrl+C: the user build binary sends SIGINT to itself. It must not have
# inherited the launcher's "ignore SIGINT".
bump; cat > user_file.c <<'EOF'
#define COIB_IMPLEMENTATION
#include "coib.h"
#include <signal.h>
#include <unistd.h>
int main(int argc, char **argv) {
    coib_begin(argc, argv);
    kill(getpid(), SIGINT);
    sleep(1);
    puts("survived");
    return 0;
}
EOF
./coib > out.txt 2>&1;   rc=$?
check "[P2] Ctrl+C: child stops (exit 130)"      test $rc -eq 130
check "[P2] Ctrl+C: child did not ignore it"     sh -c "! grep -q survived out.txt"
bump; write_script 1
./coib > /dev/null 2>&1

# =========================================================================
# [P3] self-check (needs P2: the launcher reacts to exit code 77)
# =========================================================================
bump; write_script 2
./coib > out.txt 2>&1
check "[P3] edit script: new version runs"       grep -q "SCRIPT v2" out.txt

bump; touch coib.h
./coib > out.txt 2>&1
check "[P3] edit coib.h: recompiled"             grep -q -- "-o .coib/build" out.txt

echo '#define X 1' > config.h
bump; write_script 3 '#define COIB_SELF_REBUILD_DEPS "config.h"'
./coib > /dev/null 2>&1
bump; touch config.h
./coib > out.txt 2>&1
check "[P3] edit extra dep: recompiled"          grep -q -- "-o .coib/build" out.txt

rm config.h
./coib > out.txt 2>&1;   rc=$?
check "[P3] missing dep: fails"                  test $rc -ne 0
check "[P3] missing dep: says which file"        grep -q "config.h" out.txt
check "[P3] missing dep: no rebuild loop"        sh -c "! grep -q 'still out of date' out.txt"
echo '#define X 1' > config.h
./coib > /dev/null 2>&1

.coib/build > out.txt 2>&1; rc=$?
check "[P3] run by hand, up to date: runs"       grep -q "SCRIPT v3" out.txt
bump; touch config.h
.coib/build > out.txt 2>&1; rc=$?
check "[P3] run by hand, stale: exits 77"        test $rc -eq 77
check "[P3] run by hand, stale: says ./coib"     grep -q "./coib" out.txt
check "[P3] run by hand, stale: user code skipped" sh -c "! grep -q 'SCRIPT v' out.txt"

# =========================================================================
# Custom launcher name (needs P1)
# =========================================================================
mkdir named && cd named && cp ../coib.h .
cat > b.c <<'EOF'
#define COIB_LAUNCHER_NAME "mk"
#define COIB_IMPLEMENTATION
#include "coib.h"
int main(int argc, char **argv) { coib_begin(argc, argv); puts("NAMED OK"); return 0; }
EOF
$CC b.c -o boot 2>/dev/null && ./boot > out.txt 2>&1
check "[P1] COIB_LAUNCHER_NAME: ./mk created"    test -x mk
check "[P1] COIB_LAUNCHER_NAME: no ./coib"       test ! -e coib
./mk > out.txt 2>&1
check "[P2] COIB_LAUNCHER_NAME: ./mk works"      grep -q "NAMED OK" out.txt
cd ..

echo
echo "$pass passed, $fail failed"
[ $fail -eq 0 ]
