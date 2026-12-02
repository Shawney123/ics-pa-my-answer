"""Root build entry must expose recursive Make recipes to lecture dry runs."""
from pathlib import Path
import os
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


@unittest.skipUnless(shutil.which("make"), "GNU Make is required")
class MakeEntryTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory(prefix="ics-make-entry-")
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        shutil.copy2(ROOT / "Makefile", self.root / "Makefile")
        self.lab = self.root / "lab"
        self.lab.write_text('#!/bin/sh\nprintf "%s\\n" "$*" > lab-called\n')
        self.lab.chmod(0o755)

    def install_nemu(self):
        nemu = self.root / "nemu"
        (nemu / "src").mkdir(parents=True)
        (nemu / "src/nemu-main.c").touch()
        # Just like native.mk, include the common root environment. Its own
        # targets must not leak back into NEMU or override its default goal.
        (nemu / "Makefile").write_text(
            '.DEFAULT_GOAL := app\ninclude ../Makefile\n.PHONY: app\napp:\n'
            '\t@printf "NEMU_BUILD %s\\n" "$(MAKEFLAGS)" > built\n'
        )
        return nemu

    def make(self, *args):
        env = {k: v for k, v in os.environ.items()
               if k not in {"MAKEFLAGS", "MFLAGS", "MAKELEVEL", "TARGET", "ARCH", "ICS_HOME",
                            "NEMU_HOME", "AM_HOME", "NAVY_HOME"}}
        return subprocess.run(["make", *args], cwd=self.root, env=env,
                              text=True, capture_output=True, timeout=15)

    def test_default_and_nemu_build_dry_runs_expand_child_recipes(self):
        nemu = self.install_nemu()
        for target in ((), ("build",), ("build", "TARGET=nemu")):
            with self.subTest(target=target):
                result = self.make("-nB", *target)
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                self.assertIn("NEMU_BUILD", result.stdout)
                self.assertNotIn("./lab", result.stdout)
                # Both flags propagate to the child Make. Nothing is compiled.
                self.assertRegex(result.stdout, r'NEMU_BUILD.*"[^"\n]*B[^"\n]*n')
                self.assertFalse((nemu / "built").exists())
                self.assertFalse((self.root / "lab-called").exists())

    def test_default_build_executes_only_nemu_recipe(self):
        nemu = self.install_nemu()
        result = self.make()
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("NEMU_BUILD", (nemu / "built").read_text())
        self.assertFalse((self.root / "lab-called").exists())

    def test_clean_delegates_to_nemu_and_preserves_sources_and_config(self):
        nemu = self.install_nemu()
        with (nemu / "Makefile").open("a") as makefile:
            makefile.write(".PHONY: clean\nclean:\n\trm -rf build\n")
        artifact = nemu / "build/example.o"
        artifact.parent.mkdir()
        artifact.write_text("generated object")
        config = nemu / ".config"
        config.write_text('CONFIG_ISA="riscv32"\n')
        source = nemu / "src/nemu-main.c"
        source.write_text("/* student work */\n")
        preview = self.make("-n", "clean")
        self.assertEqual(preview.returncode, 0, preview.stdout + preview.stderr)
        self.assertIn("rm -rf build", preview.stdout)
        self.assertTrue(artifact.exists())
        for _ in range(2):
            result = self.make("clean")
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertFalse(artifact.parent.exists())
            self.assertEqual(config.read_text(), 'CONFIG_ISA="riscv32"\n')
            self.assertEqual(source.read_text(), "/* student work */\n")
            self.assertFalse((self.root / "lab-called").exists())

    def test_clean_without_nemu_does_not_fetch_or_invoke_lab(self):
        result = self.make("clean")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("nothing to clean", result.stdout)
        self.assertFalse((self.root / "nemu").exists())
        self.assertFalse((self.root / "lab-called").exists())

    def test_help_and_other_build_targets_remain_explicit(self):
        result = self.make("help")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual((self.root / "lab-called").read_text().strip(), "--help")
        result = self.make("build", "TARGET=am", "ARCH=native")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual((self.root / "lab-called").read_text().strip(), "build am --arch native")

    def test_nemu_locates_itself_before_including_filelists(self):
        # The actual top-level NEMU Makefile must resolve its own directory
        # immediately; recursive ?= would later point into src/filelist.mk.
        source = ROOT / "nemu/Makefile"
        if not source.is_file():
            self.skipTest("NEMU is not initialized; no project is downloaded")
        nemu = self.install_nemu()
        shutil.copy2(source, nemu / "Makefile")
        (nemu / "src/filelist.mk").touch()
        (nemu / "scripts").mkdir()
        (nemu / "scripts/config.mk").touch()
        (nemu / "scripts/native.mk").write_text(
            '.DEFAULT_GOAL := app\n.PHONY: app\napp:\n'
            '\t@printf "NEMU_RESOLVED %s\\n" "$(NEMU_HOME)"\n'
        )
        result = self.make("-C", "nemu", "-nB")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn('"' + str(nemu) + '"', result.stdout)
        self.assertNotIn(str(nemu / "src/scripts"), result.stdout + result.stderr)

    def test_missing_nemu_explains_manual_initialization(self):
        result = self.make()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("bash init.sh nemu", result.stderr)
        self.assertFalse((self.root / "nemu").exists())
        self.assertFalse((self.root / "lab-called").exists())


if __name__ == "__main__":
    unittest.main()
