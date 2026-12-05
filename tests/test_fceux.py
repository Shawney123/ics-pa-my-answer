"""Real GCC regressions for supplied FCEUX code; never require or fetch a ROM."""
import contextlib
import io
from pathlib import Path
import shutil
import subprocess
import sys
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import clangd
import lab


@unittest.skipUnless(
    shutil.which("g++") and (ROOT / "fceux-am/src/fceu.h").is_file()
    and (ROOT / "abstract-machine/Makefile").is_file(),
    "FCEUX, AM and g++ must be installed; tests do not fetch optional projects",
)
class FceuxCompilerTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        env = {**lab.environment(), "LC_ALL": "C", "MAKEFLAGS": "", "MFLAGS": ""}
        with contextlib.redirect_stdout(io.StringIO()):
            entries = clangd.read_target(ROOT, env, "fceux-am", "ARCH=native", "archive")
        cls.commands = {entry["file"]: entry for entry in entries}

    def check_source(self, relative):
        entry = self.commands[str(ROOT / relative)]
        # Preserve real native flags, especially -Wall and -Werror. Only avoid
        # writing objects/dependencies: these regressions need no generated ROM.
        args = []
        original = iter(entry["arguments"])
        for arg in original:
            if arg == "-o":
                next(original)
            elif arg not in {"-c", "-MMD"}:
                args.append(arg)
        self.assertIn("-Werror", args)
        self.assertIn("-Wall", args)
        result = subprocess.run(
            [*args, "-fsyntax-only"], cwd=entry["directory"],
            text=True, capture_output=True, timeout=90,
        )
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_mapper_including_fceu_compiles_with_werror(self):
        self.check_source("fceux-am/src/boards/01-222.cpp")

    def test_ines_has_no_unused_digest_computation(self):
        self.check_source("fceux-am/src/ines.cpp")


if __name__ == "__main__":
    unittest.main()
