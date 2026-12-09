#!/usr/bin/env python3
"""Regression tests for the coib launcher (Linux).

Run from the repository root:
    python3 tests/test_launcher.py              all tests
    python3 tests/test_launcher.py -v           one line per test
    python3 tests/test_launcher.py -k args      only tests whose name contains "args"

Environment:
    COIB_HEADER=path/to/coib.h   header to test (default: coib.h next to tests/)
    CC=clang                     compiler for the manual bootstrap compile
    COIB_STRICT=1                also require zero warnings with -Wall -Wextra

Each test gets a fresh temporary folder with a copy of coib.h and a small
build.c, so the repository is never touched.

Adding a test: write a method named test_something in LauncherTests.
`self.p` is the fresh project; see the Project class for the helpers.
"""

import inspect
import os
import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
HEADER = Path(os.environ.get("COIB_HEADER", REPO / "coib.h")).resolve()
CC = os.environ.get("CC", "cc")


def read_layout(header: Path):
    """Read COIB_DIR, the builder path and the launcher name from the header,
    so renaming them there doesn't break the tests."""
    text = header.read_text()
    d = re.search(r'^#define\s+COIB_DIR\s+"([^"]+)"', text, re.M)
    b = re.search(r'^#define\s+COIB_USER_BIN\s+COIB_DIR\s+"([^"]+)"', text, re.M)
    n = re.search(r'^#define\s+COIB_LAUNCHER_NAME\s+"([^"]+)"', text, re.M)
    if not (d and b and n):
        raise SystemExit(f"could not read COIB_DIR / COIB_USER_BIN / COIB_LAUNCHER_NAME from {header}")
    return d.group(1), d.group(1) + b.group(1), n.group(1)


DIR, BUILDER, LAUNCHER = read_layout(HEADER)

# A build script that prints its version and arguments, and exits with argv[1].
SCRIPT = """{prelude}
#define COIB_IMPLEMENTATION
#include "coib.h"
int main(int argc, char **argv) {{
    COIB_INIT(argc, argv);
    printf("SCRIPT v{version} argc=%d", argc);
    for (int i = 1; i < argc; i++) printf(" [%s]", argv[i]);
    printf("\\n");
    return argc > 1 ? atoi(argv[1]) : 0;
}}
"""

# A build script that kills itself with SIGINT, as Ctrl+C would.
SCRIPT_SIGINT = """
#define COIB_IMPLEMENTATION
#include "coib.h"
#include <signal.h>
int main(int argc, char **argv) {
    COIB_INIT(argc, argv);
    kill(getpid(), SIGINT);
    sleep(1);
    puts("survived");
    return 0;
}
"""


class Project:
    """A throwaway project folder with coib.h and build.c."""

    def __init__(self, root: Path):
        self.root = root
        shutil.copy(HEADER, root / "coib.h")
        self.write_script(1)

    def path(self, name) -> Path:
        return self.root / name

    def exists(self, name) -> bool:
        return self.path(name).exists()

    def read(self, name) -> str:
        return self.path(name).read_text()

    def write(self, name, text):
        self.path(name).write_text(text)

    def append(self, name, text):
        with open(self.path(name), "a") as f:
            f.write(text)

    def write_script(self, version, prelude=""):
        self.write("build.c", SCRIPT.format(version=version, prelude=prelude))

    def run(self, *cmd, env=None):
        """Run a command in the project folder. Returns (exit code, stdout+stderr).
        Exit codes of processes killed by a signal are reported as 128+signal,
        like a shell would."""
        full_env = dict(os.environ)
        full_env.pop("COIB_DEBUG", None)   # your shell's setting must not leak in
        full_env.update(env or {})
        r =subprocess.run(list(cmd), cwd=self.root, env=full_env,
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        rc = r.returncode if r.returncode >= 0 else 128 - r.returncode
        return rc, r.stdout

    def compile(self, output="boot", *flags):
        return self.run(CC, *flags, "build.c", "-o", output)

    def launcher(self, *args, env=None):
        return self.run(f"./{LAUNCHER}", *args, env=env)

    def bootstrap(self, name="boot"):
        """Compile build.c and run it once: creates the launcher."""
        rc, out = self.compile(name)
        assert rc == 0, f"build.c doesn't compile:\n{out}"
        return self.run(f"./{name}")

    def ready(self):
        """Bootstrap, then run the launcher once: the builder exists."""
        self.bootstrap()
        rc, out = self.launcher()
        assert rc == 0, f"first launcher run failed:\n{out}"

    def mtime(self, name) -> int:
        return self.path(name).stat().st_mtime_ns

    def make_old(self, name, seconds=10):
        """Move a file's timestamp into the past, so anything written next
        is newer, whatever the filesystem's timestamp resolution."""
        t = self.path(name).stat().st_mtime - seconds
        os.utime(self.path(name), (t, t))


class LauncherTests(unittest.TestCase):

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.p = Project(Path(self.tmp.name))

    def tearDown(self):
        self.tmp.cleanup()

    # ------------------------------------------------------------- compiling

    def test_compiles_user_side(self):
        rc, out = self.p.compile()
        self.assertEqual(rc, 0, out)

    def test_compiles_launcher_side(self):
        self.p.write("l.c", '#define COIB_LAUNCHER\n#define COIB_USER_SRC "build.c"\n'
                            '#define COIB_HEADER "coib.h"\n#include COIB_HEADER\n')
        rc, out = self.p.run(CC, "-c", "l.c", "-o", "l.o")
        self.assertEqual(rc, 0, out)

    @unittest.skipUnless(os.environ.get("COIB_STRICT"), "set COIB_STRICT=1 to enable")
    def test_no_warnings(self):
        self.p.write("l.c", '#define COIB_LAUNCHER\n#define COIB_USER_SRC "build.c"\n'
                            '#define COIB_HEADER "coib.h"\n#include COIB_HEADER\n')
        for src in ("build.c", "l.c"):
            rc, out = self.p.run(CC, "-Wall", "-Wextra", "-c", src, "-o", "x.o")
            self.assertNotIn("warning", out, f"{src}:\n{out}")

    # ------------------------------------------------------------- bootstrap

    def test_bootstrap_named_like_launcher_is_refused(self):
        self.p.compile(LAUNCHER)
        rc, out = self.p.run(f"./{LAUNCHER}")
        self.assertNotEqual(rc, 0)
        self.assertIn("different names", out)
        self.assertFalse(self.p.exists(f"{DIR}/launcher.c"))

    def test_bootstrap(self):
        rc, out = self.p.bootstrap("boot")
        self.assertEqual(rc, 0, out)
        self.assertNotIn("SCRIPT", out, "user code must not run during bootstrap")
        self.assertTrue(self.p.exists(LAUNCHER), "launcher not created")
        self.assertIn('"build.c"', self.p.read(f"{DIR}/launcher.c"))
        self.assertIn("boot", self.p.read(f"{DIR}/IBL"))
        self.assertTrue(self.p.exists(f"{DIR}/.gitignore"))

    # -------------------------------------------------------------- launcher

    def test_first_run(self):
        self.p.bootstrap("boot")
        rc, out = self.p.launcher()
        self.assertEqual(rc, 0, out)
        self.assertFalse(self.p.exists("boot"), "bootstrap binary not deleted")
        self.assertFalse(self.p.exists(f"{DIR}/IBL"), "IBL not deleted")
        self.assertTrue(self.p.exists(BUILDER), "builder not compiled")
        self.assertIn("SCRIPT v1 argc=1", out)
        self.assertNotIn("DEBUG", out)

    def test_no_change_no_recompile(self):
        self.p.ready()
        before = self.p.mtime(BUILDER)
        rc, out = self.p.launcher()
        self.assertEqual(self.p.mtime(BUILDER), before, "builder was recompiled")
        self.assertIn("SCRIPT v1", out)

    def test_args_and_exit_code(self):
        self.p.ready()
        rc, out = self.p.launcher("3", "two words")
        self.assertEqual(rc, 3)
        self.assertIn("argc=3 [3] [two words]", out)

    def test_debug_env(self):
        self.p.ready()
        _, out = self.p.launcher(env={"COIB_DEBUG": "1"})
        self.assertIn("DEBUG", out)
        _, out = self.p.launcher(env={"COIB_DEBUG": "0"})
        self.assertNotIn("DEBUG", out)

    # -------------------------------------------------------------- rebuilds

    def test_edit_script_rebuilds(self):
        self.p.ready()
        self.p.make_old(BUILDER)
        self.p.write_script(2)
        _, out = self.p.launcher()
        self.assertIn("SCRIPT v2", out)

    def test_edit_header_rebuilds(self):
        self.p.ready()
        self.p.make_old(BUILDER)
        before = self.p.mtime(BUILDER)
        self.p.append("coib.h", "\n/* touched */\n")
        self.p.launcher()
        self.assertNotEqual(self.p.mtime(BUILDER), before, "builder not recompiled")

    def test_deleted_builder_rebuilds(self):
        self.p.ready()
        self.p.path(BUILDER).unlink()
        _, out = self.p.launcher()
        self.assertIn("SCRIPT v1", out)

    def test_deleted_dir_rebuilds(self):
        self.p.ready()
        shutil.rmtree(self.p.path(DIR))
        rc, out = self.p.launcher()
        self.assertEqual(rc, 0, out)
        self.assertIn("SCRIPT v1", out)

    # ---------------------------------------------------------------- errors

    def test_compile_error(self):
        self.p.ready()
        self.p.make_old(BUILDER)
        self.p.append("build.c", "\noops\n")
        rc, out = self.p.launcher()
        self.assertNotEqual(rc, 0)
        self.assertNotIn("SCRIPT", out, "old builder must not run")
        self.p.write_script(3)
        _, out = self.p.launcher()
        self.assertIn("SCRIPT v3", out, "doesn't recover after the fix")

    def test_sigint(self):
        self.p.ready()
        self.p.make_old(BUILDER)
        self.p.write("build.c", SCRIPT_SIGINT)
        rc, out = self.p.launcher()
        self.assertEqual(rc, 130, out)
        self.assertNotIn("survived", out, "builder ignored SIGINT")

    # ------------------------------------------------------ custom launcher

    def test_custom_launcher_name(self):
        self.p.write_script(1, prelude='#define COIB_LAUNCHER_NAME "mk"')
        self.p.bootstrap("boot")
        self.assertTrue(self.p.exists("mk"))
        self.assertFalse(self.p.exists(LAUNCHER) and LAUNCHER != "mk")
        _, out = self.p.run("./mk")
        self.assertIn("SCRIPT v1", out)
        self.assertFalse(self.p.exists("boot"))


def test_line(cls, name):
    """Line where a test method is defined (looking through decorators)."""
    return inspect.unwrap(getattr(cls, name)).__code__.co_firstlineno


class NamedResult(unittest.TextTestResult):
    """One line per test: status, test name, and the line where it's defined,
    e.g.  FAIL  test_args_and_exit_code  (line 214)"""

    def _line(self, status, test, detail=""):
        line = test_line(type(test), test._testMethodName)
        self.stream.writeln(f"{status:4}  {test._testMethodName}  (line {line}){detail}")
        self.stream.flush()

    def addSuccess(self, test):
        unittest.TestResult.addSuccess(self, test)
        self._line("ok", test)

    def addFailure(self, test, err):
        unittest.TestResult.addFailure(self, test, err)
        self._line("FAIL", test)

    def addError(self, test, err):
        unittest.TestResult.addError(self, test, err)
        self._line("ERR", test)

    def addSkip(self, test, reason):
        unittest.TestResult.addSkip(self, test, reason)
        self._line("skip", test, f"  - {reason}")


if __name__ == "__main__":
    # Run the tests in the order they're written in this file.
    loader = unittest.TestLoader()
    loader.sortTestMethodsUsing = lambda a, b: (test_line(LauncherTests, a)
                                                - test_line(LauncherTests, b))
    unittest.main(testLoader=loader,
                  testRunner=unittest.TextTestRunner(resultclass=NamedResult))
