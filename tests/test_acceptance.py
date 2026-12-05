"""Regression checks for selection, isolation, error status and public reports."""
import contextlib
import io
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import acceptance
import lab

STAGES = json.loads((ROOT / "docs/stages.json").read_text())["stages"]


class SelectionTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        self.context = patch.object(lab, "ROOT", self.root)
        self.context.start()
        self.addCleanup(self.context.stop)
        manifest = patch.object(lab, "load_stages", return_value=STAGES)
        manifest.start()
        self.addCleanup(manifest.stop)

    def check(self, *args, **kwargs):
        with contextlib.redirect_stdout(io.StringIO()):
            return acceptance.check(lab, *args, **kwargs)

    def test_listing_has_no_build_fetch_or_generated_output(self):
        with patch.object(acceptance.Runner, "execute") as execute, patch.object(lab, "fetch") as fetch:
            self.assertEqual(self.check(listing=True), 0)
            execute.assert_not_called()
            fetch.assert_not_called()
        self.assertEqual(list(self.root.iterdir()), [])
        self.assertTrue(all(acceptance.cases(lab, s["id"]) for s in lab.load_stages() if s["id"] != "pa2.cpu"))

    def test_case_names_are_unique_within_each_stage(self):
        for stage in STAGES:
            with self.subTest(stage=stage["id"]):
                names = [c.name for c in acceptance.cases(lab, stage["id"])]
                self.assertEqual(len(names), len(set(names)))

    def test_unknown_case_and_empty_selection_are_errors(self):
        with self.assertRaisesRegex(ValueError, "未知"):
            self.check("pa1.expr", ["typo"])
        with self.assertRaisesRegex(ValueError, "指定阶段"):
            self.check()
        with self.assertRaisesRegex(ValueError, "positive"):
            self.check("pa1.expr", timeout=0)

    def test_single_case_never_runs_unfinished_neighbors(self):
        seen = []
        with patch.object(acceptance.Runner, "execute", lambda _, case: seen.append(case.name)):
            self.assertEqual(self.check("pa1.expr", ["number", "number"]), 0)
        self.assertEqual(seen, ["number"])

    def test_optional_cases_require_explicit_selection(self):
        seen = []
        with patch.object(acceptance.Runner, "execute", lambda _, case: seen.append(case.name)):
            self.assertEqual(self.check("pa2.klib"), 0)
            self.assertNotIn("snprintf", seen)
            self.assertEqual(self.check("pa2.klib", ["snprintf"]), 0)
            self.assertEqual(seen[-1], "snprintf")

    def test_cli_selection_errors_return_two(self):
        with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
            self.assertEqual(lab.main(["check", "pa1.expr", "--case", "typo"]), 2)

    def test_failures_continue_and_report_cannot_hide_them(self):
        seen = []
        def execute(runner, case):
            seen.append(case.name)
            if case.name == "number":
                raise acceptance.CheckFailure("wrong answer")
        report = self.root / "result.json"
        with patch.object(acceptance.Runner, "execute", execute):
            self.assertEqual(self.check("pa1.expr", ["number", "add-sub"], report=report), 1)
        data = json.loads(report.read_text())
        self.assertEqual(seen, ["number", "add-sub"])
        self.assertEqual([r["status"] for r in data["results"]], ["FAIL", "PASS"])
        self.assertEqual(data["counts"]["FAIL"], 1)
        self.assertTrue((self.root / data["results"][0]["log"]).is_file())

    def test_missing_environment_and_manual_never_pass(self):
        self.assertEqual(self.check("pa2.klib", ["strlen"]), 2)
        self.assertEqual(self.check("pa2.trace", ["itrace"]), 2)

    def test_timeout_is_failed_case_with_output_logged(self):
        error = subprocess.TimeoutExpired(["driver"], 1, output=b"before timeout")
        with patch.object(acceptance.Runner, "execute", side_effect=error):
            self.assertEqual(self.check("pa1.expr", ["number"]), 1)
        self.assertIn("before timeout", (self.root / "tests/build/acceptance/pa1.expr/number.log").read_text())

    def test_disabled_devices_are_reported_before_building(self):
        (self.root / "abstract-machine").mkdir()
        runner = acceptance.Runner(lab, 15)
        case = next(c for c in acceptance.cases(lab, "pa2.ioe") if c.name == "timer")
        with patch.object(runner, "nemu") as build:
            with self.assertRaisesRegex(ValueError, "HAS_TIMER"):
                runner.guest(case)
            build.assert_not_called()

    def test_cpu_case_names_are_discovered_without_fetching(self):
        directory = self.root / "am-kernels/tests/cpu-tests/tests"
        directory.mkdir(parents=True)
        (directory / "add.c").touch()
        self.assertEqual([c.name for c in acceptance.cases(lab, "pa2.cpu")], ["add"])
        with patch.object(lab, "check_cpu", return_value=1):
            self.assertEqual(self.check("pa2.cpu", ["add"]), 1)


@unittest.skipUnless(shutil.which("gcc"), "gcc required")
class KlibIsolationTests(unittest.TestCase):
    def test_one_implemented_function_passes_without_other_klib_functions(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            include = root / "abstract-machine/klib/include"
            include.mkdir(parents=True)
            (root / "abstract-machine/am/include").mkdir(parents=True)
            src = root / "abstract-machine/klib/src"
            src.mkdir(parents=True)
            (include / "klib.h").write_text('#include <stddef.h>\nsize_t strlen(const char *s);\n')
            (src / "string.c").write_text('size_t strlen(const char *s) {size_t n=0; while(s[n]) n++; return n;}\nvoid unfinished(void) {extern void missing(void); missing();}\n'.replace('size_t strlen', '#include <stddef.h>\nsize_t strlen', 1))
            (src / "stdio.c").write_text('void unused(void) {extern void also_missing(void); also_missing();}\n')
            (root / "tests/acceptance").mkdir(parents=True)
            shutil.copy2(ROOT / "tests/acceptance/klib.c", root / "tests/acceptance/klib.c")
            with patch.object(lab, "ROOT", root), patch.object(lab, "load_stages", return_value=STAGES), contextlib.redirect_stdout(io.StringIO()):
                self.assertEqual(acceptance.check(lab, "pa2.klib", ["strlen"]), 0)
            # A deliberately wrong implementation must fail the same assertions.
            (src / "string.c").write_text('#include <stddef.h>\nsize_t strlen(const char *s) {return 0;}\n')
            with patch.object(lab, "ROOT", root), patch.object(lab, "load_stages", return_value=STAGES), contextlib.redirect_stdout(io.StringIO()):
                self.assertEqual(acceptance.check(lab, "pa2.klib", ["strlen"]), 1)


if __name__ == "__main__":
    unittest.main()
