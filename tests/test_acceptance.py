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
        self.assertIn("before timeout", (self.root / "tests/build/acceptance/pa1.expr/number.raw.log").read_text())

    def test_reading_log_shows_inputs_and_failure_values_without_compiler_noise(self):
        def execute(runner, case):
            runner.build_transcript.append("gcc -O2 driver.c -o driver\ncompiler chatter")
            runner.output("NEMU banner\n@@PA:INPUT\t1+2\n@@PA:EXPECTED\t3\n"
                          "@@PA:ACTUAL\t4\n@@PA:FAIL\t\nnoise after assertion")
            raise acceptance.CheckFailure("wrong answer")
        report = self.root / "result.json"
        with patch.object(acceptance.Runner, "execute", execute):
            self.assertEqual(self.check("pa1.expr", ["add-sub"], report=report), 1)
        result = json.loads(report.read_text())["results"][0]
        log = (self.root / result["log"]).read_text()
        for text in ("1+2", "预期: 3", "实际: 4"):
            self.assertIn(text, log)
        for text in ("gcc", "chatter", "banner", "noise after"):
            self.assertNotIn(text, log)
        self.assertIn("gcc", (self.root / result["build_log"]).read_text())
        self.assertIn("noise after", (self.root / result["raw_log"]).read_text())
        self.assertEqual(result["inputs"][0]["actual"], ["4"])

    def test_passing_inputs_visible_but_expectations_only_shown_on_failure(self):
        def execute(runner, case):
            runner.output("@@PA:INPUT\t42\n@@PA:EXPECTED\t42\n@@PA:ACTUAL\t42\n@@PA:PASS\t\n")
        with patch.object(acceptance.Runner, "execute", execute):
            self.assertEqual(self.check("pa1.expr", ["number"]), 0)
        log = (self.root / "tests/build/acceptance/pa1.expr/number.log").read_text()
        self.assertIn("输入 1:\n  42", log)
        self.assertNotIn("预期:", log)

    def test_abort_and_timeout_retain_last_input_and_expected(self):
        for mode in ("abort", "timeout"):
            with self.subTest(mode=mode):
                runner = acceptance.Runner(lab, 1)
                packet = "@@PA:INPUT\t1/0\n@@PA:EXPECTED\tsuccess=false\n"
                result = subprocess.CompletedProcess(["driver"], -6, packet)
                error = subprocess.TimeoutExpired(["driver"], 1, output=packet.encode())
                kwargs = {"return_value": result} if mode == "abort" else {"side_effect": error}
                with patch("acceptance.subprocess.run", **kwargs):
                    with self.assertRaises(acceptance.CheckFailure) as caught:
                        runner.command(["driver"])
                case = acceptance.Case("divide-zero", "除零", "expr")
                items = runner.results(case, "FAIL", str(caught.exception))
                log = runner.reading_log(case, "FAIL", str(caught.exception), items)
                self.assertIn("1/0", log)
                self.assertIn("预期: success=false", log)
                self.assertIn("信号" if mode == "abort" else "超时", log)

    def test_build_failure_keeps_stderr_in_build_log(self):
        result = subprocess.CompletedProcess(["gcc"], 1, "fatal error: fixture.h missing")
        runner = acceptance.Runner(lab, 1)
        with patch("acceptance.subprocess.run", return_value=result):
            with self.assertRaises(RuntimeError):
                runner.command(["gcc", "probe.c"], build=True)
        self.assertEqual(runner.transcript, [])
        self.assertIn("fatal error", "\n".join(runner.build_transcript))

    def test_all_random_inputs_retained_and_monitor_stdin_recorded(self):
        runner = acceptance.Runner(lab, 1)
        for i in range(100):
            runner.output(f"@@PA:INPUT\texpression-{i}\n@@PA:EXPECTED\t{i}\n@@PA:ACTUAL\t{i}\n@@PA:PASS\t\n")
        case = acceptance.Case("random", "随机算术", "expr")
        items = runner.results(case, "PASS", "")
        self.assertEqual(len(items), 100)
        self.assertEqual(items[-1]["input"], "expression-99")
        runner.events = []
        with patch.object(runner, "nemu"), patch.object(runner, "command", return_value="(nemu) p 1+2\n3") as command:
            runner.monitor("p 1+2\nq\n", "打印 3")
        self.assertEqual(command.call_args.kwargs["input"], "p 1+2\nq\n")
        items = runner.results(case, "PASS", "")
        self.assertEqual(items[0]["input"], "p 1+2\nq")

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
        with patch.object(acceptance.Runner, "cpu", side_effect=acceptance.CheckFailure("bad trap")):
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
            for name in ("klib.c", "report.h"):
                shutil.copy2(ROOT / "tests/acceptance" / name, root / "tests/acceptance" / name)
            with patch.object(lab, "ROOT", root), patch.object(lab, "load_stages", return_value=STAGES), contextlib.redirect_stdout(io.StringIO()):
                self.assertEqual(acceptance.check(lab, "pa2.klib", ["strlen"]), 0)
            # A deliberately wrong implementation must fail the same assertions.
            (src / "string.c").write_text('#include <stddef.h>\nsize_t strlen(const char *s) {return 0;}\n')
            with patch.object(lab, "ROOT", root), patch.object(lab, "load_stages", return_value=STAGES), contextlib.redirect_stdout(io.StringIO()):
                self.assertEqual(acceptance.check(lab, "pa2.klib", ["strlen"]), 1)


if __name__ == "__main__":
    unittest.main()
