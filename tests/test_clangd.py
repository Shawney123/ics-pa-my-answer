"""Editor tooling tests; do not require PA algorithms or installed clangd."""
import contextlib
import io
import json
from pathlib import Path
import shlex
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import clangd
from architectures import ARCHITECTURES


class CommandParserTests(unittest.TestCase):
    def test_recursive_directories_and_quoted_macros(self):
        root = Path("/tmp/student's workspace")
        child = root / "abstract-machine/am"
        args = ["riscv64-linux-gnu-gcc", "-std=gnu11", '-DARCH_H="arch/riscv.h"',
                "-I" + str(root / "abstract-machine/am/include"),
                "-march=rv64g", "-march=rv32im_zicsr", "-mabi=ilp32",
                "-c", "-o", "build/cte.o", "src/riscv/nemu/cte.c"]
        output = (f"make: Entering directory '{root}'\n"
                  f"make[1]: Entering directory '{child}'\n{shlex.join(args)}\n"
                  f"make[1]: Leaving directory '{child}'\n"
                  "gcc -std=gnu11 -c -o main.o main.c\n"
                  f"make: Leaving directory '{root}'\n")
        entries = clangd.parse_commands(output, root)
        self.assertEqual(len(entries), 2)
        self.assertEqual(entries[0]["directory"], str(child))
        self.assertEqual(entries[0]["file"], str(child / "src/riscv/nemu/cte.c"))
        self.assertEqual(entries[0]["arguments"][1:], args[1:])
        self.assertEqual(entries[1]["file"], str(root / "main.c"))

    def test_ignores_echo_link_archive_and_does_not_execute_recipes(self):
        output = ('echo gcc -c fake.c\n'
                  'g++ -o program main.o\n'
                  'ar rcs lib.a main.o\n'
                  "echo 'unterminated prose\n"
                  'touch /should-never-exist\n')
        self.assertEqual(clangd.parse_commands(output, Path("/tmp")), [])

    def test_cc_and_cxx_assembly_commands_are_recognized(self):
        output = ("cc -std=gnu11 -c -o output.c actual.c\n"
                  "g++ -std=c++17 -c app.cpp -o app.o\n"
                  "riscv64-linux-gnu-gcc -c trap.S -o trap.o\n")
        entries = clangd.parse_commands(output, Path("/tmp"))
        self.assertEqual([Path(e["file"]).name for e in entries], ["actual.c", "app.cpp", "trap.S"])
        self.assertIn("-std=c++17", entries[1]["arguments"])

    def test_compiler_wrapper_symlink_preserves_driver_name(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            wrapper = root / "ccache"
            wrapper.touch()
            driver = root / "g++"
            driver.symlink_to(wrapper)
            with patch.object(clangd.shutil, "which", return_value=str(driver)):
                entries = clangd.parse_commands("g++ -std=c++17 -c main.cpp", root)
            self.assertEqual(entries[0]["arguments"][0], str(driver))
            self.assertNotEqual(entries[0]["arguments"][0], str(wrapper))

    def test_compound_compiler_recipe_fails_loudly(self):
        with self.assertRaisesRegex(ValueError, "compound"):
            clangd.parse_commands("gcc -c main.c && echo done", Path("/tmp"))

    def test_incomplete_directory_output_is_not_silently_accepted(self):
        with self.assertRaisesRegex(ValueError, "Incomplete"):
            clangd.parse_commands("make: Entering directory '/tmp/project'", Path("/tmp"))
        with self.assertRaisesRegex(ValueError, "Unbalanced"):
            clangd.parse_commands("make: Leaving directory '/wrong'", Path("/tmp"))

    def test_rebinding_does_not_mutate_original_or_reuse_object_output(self):
        entry = {"directory": "/tmp", "file": "/tmp/expr.c",
                 "arguments": ["gcc", "-DTEST=1", "-c", "-o", "expr.o", "expr.c"]}
        before = json.dumps(entry)
        header = clangd.rebind(entry, Path("/tmp/token.h"), "-include", "stdint.h")
        self.assertEqual(header["file"], "/tmp/token.h")
        self.assertIn("/tmp/token.h", header["arguments"])
        self.assertNotIn("expr.o", header["arguments"])
        self.assertIn("-DTEST=1", header["arguments"])
        self.assertEqual(json.dumps(entry), before)


class GenerationTests(unittest.TestCase):
    def test_fceux_is_optional_and_uses_host_flags_for_every_isa(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            self.assertFalse(clangd.available(root, "fceux-am"))
            (root / "fceux-am").mkdir()
            self.assertTrue(clangd.available(root, "fceux-am"))
        for arch in ARCHITECTURES.values():
            for host_only in (False, True):
                with self.subTest(isa=arch.isa, host_only=host_only):
                    target = next(t for t in clangd.targets(arch, host_only) if t[0] == "fceux-am")
                    self.assertEqual(target, ("fceux-am", "ARCH=native", "archive"))

    def test_missing_generated_headers_does_not_replace_database(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            database = root / "compile_commands.json"
            database.write_text("previous database")
            with patch.object(clangd, "read_target") as read:
                with self.assertRaisesRegex(ValueError, "config missing"):
                    clangd.generate(root, {})
                read.assert_not_called()
            self.assertEqual(database.read_text(), "previous database")

    def test_failed_target_preserves_database(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            config = root / "nemu/include/generated/autoconf.h"
            config.parent.mkdir(parents=True)
            config.write_text("/* preserved */")
            database = root / "compile_commands.json"
            database.write_text("previous database")
            error = subprocess.CalledProcessError(2, ["make"], output="build error")
            with patch.object(clangd, "read_target", side_effect=error):
                with self.assertRaises(subprocess.CalledProcessError):
                    clangd.generate(root, {})
            self.assertEqual(database.read_text(), "previous database")
            self.assertEqual(config.read_text(), "/* preserved */")

    def test_generation_preserves_host_and_prefers_rv32_shared_headers(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            config = root / "nemu/include/generated/autoconf.h"
            config.parent.mkdir(parents=True)
            config.write_text("/* student config */")
            header = root / "abstract-machine/am/include/am.h"
            header.parent.mkdir(parents=True)
            header.write_text("/* shared header */")

            def entry(path, compiler, arch, *extra):
                return {"directory": str(root), "file": str(root / path),
                        "arguments": [compiler, "-D" + arch, *extra, '-DARCH_H="arch/riscv.h"', "-c", "-o", "template.o", str(root / path)]}

            shared = "abstract-machine/klib/src/string.c"
            platform = "abstract-machine/am/src/native/platform.c"
            batches = {
                "tests/am-smoke": [entry("tests/am-smoke/main.c", "gcc", "__ISA_NATIVE__"),
                                   entry(shared, "gcc", "__ISA_NATIVE__"),
                                   entry(platform, "gcc", "__ISA_NATIVE__")],
                "nemu": [entry("nemu/src/monitor/sdb/expr.c", "gcc", "__GUEST_ISA__=riscv32")],
                "nanos-lite": [entry(shared, "riscv64-linux-gnu-gcc", "__ISA_RISCV32__")],
                "fceux-am": [entry("fceux-am/src/boards/108.cpp", "g++", "__ISA_NATIVE__", "-DPSS_STYLE=1")],
                "am-kernels/tests/cpu-tests": [entry("am-kernels/tests/cpu-tests/tests/add.c",
                                                     "riscv64-linux-gnu-gcc", "__ISA_RISCV32__")],
            }
            env = {"LC_ALL": "zh_CN.UTF-8", "MAKEFLAGS": "-j8", "MFLAGS": "-j8"}
            original = dict(env)

            def fake_read(root_arg, env_arg, path, *flags, source=None):
                self.assertEqual(root_arg, root)
                self.assertEqual(env_arg["LC_ALL"], "C")
                self.assertEqual(env_arg["MAKEFLAGS"], "")
                self.assertEqual(env_arg["MFLAGS"], "")
                if source is not None:
                    self.assertIn("include $(AM_HOME)/Makefile", source)
                    self.assertIn("-", flags)
                return batches[path]

            (root / "fceux-am").mkdir()
            (root / "nanos-lite").mkdir()
            (root / "navy-apps/libs/libc/include").mkdir(parents=True)
            (root / "navy-apps/libs/libc/include/elf.h").touch()
            (root / "am-kernels").mkdir()
            targets = (("tests/am-smoke", "ARCH=native"), ("nemu",),
                       ("nanos-lite", "ARCH=riscv32-nemu"), ("fceux-am", "ARCH=native", "archive"))
            with patch.object(clangd, "targets", return_value=targets), patch.object(clangd, "read_target", fake_read):
                with contextlib.redirect_stdout(io.StringIO()):
                    database = clangd.generate(root, env)
                    first = database.read_text()
                    clangd.generate(root, env)
            self.assertEqual(first, database.read_text())
            commands = {entry["file"]: entry for entry in json.loads(first)}
            self.assertIn("-D__ISA_RISCV32__", commands[str(header)]["arguments"])
            self.assertIn("--target=riscv32-unknown-elf", commands[str(header)]["arguments"])
            self.assertNotIn("--target=riscv32-unknown-elf", commands[str(root / platform)]["arguments"])
            self.assertIn("-D__ISA_NATIVE__", commands[str(root / platform)]["arguments"])
            self.assertIn("-D__GUEST_ISA__=riscv32", commands[str(root / "tests/expr-driver.c")]["arguments"])
            fceux = commands[str(root / "fceux-am/src/boards/108.cpp")]["arguments"]
            self.assertIn("-DPSS_STYLE=1", fceux)
            self.assertNotIn("--target=riscv32-unknown-elf", fceux)
            self.assertEqual(env, original)
            self.assertEqual(config.read_text(), "/* student config */")
            self.assertEqual(list(root.glob(".compile_commands-*")), [])

    def test_dry_run_is_serial_and_never_shell_executes_printed_commands(self):
        output = "gcc -std=gnu11 -c main.c -o main.o\n"
        result = subprocess.CompletedProcess(["make"], 0, stdout=output)
        with patch.object(clangd.subprocess, "run", return_value=result) as run:
            with contextlib.redirect_stdout(io.StringIO()):
                entries = clangd.read_target(Path("/tmp/project"), {}, "nemu", "image")
        args, kwargs = run.call_args
        self.assertIn("-Bn", args[0])
        self.assertIn("-j1", args[0])
        self.assertIn("--print-directory", args[0])
        self.assertFalse(kwargs.get("shell", False))
        self.assertEqual(len(entries), 1)

    def test_workspace_only_disables_duplicate_engine_not_clang_diagnostics(self):
        settings = json.loads((ROOT / ".vscode/settings.json").read_text())
        self.assertEqual(settings["C_Cpp.intelliSenseEngine"], "disabled")
        self.assertEqual(settings["clangd.path"], "/usr/bin/clangd")
        self.assertEqual(settings["files.associations"][".clangd"], "yaml")
        self.assertIn("--query-driver=/usr/bin/gcc,/usr/bin/g++", settings["clangd.arguments"])
        config = (ROOT / ".clangd").read_text()
        self.assertNotIn("Suppress:", config)
        self.assertNotIn("-w]", config)
        self.assertNotIn("-Wno-everything", config)


if __name__ == "__main__":
    unittest.main()
