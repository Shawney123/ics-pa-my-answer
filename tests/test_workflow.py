"""Infrastructure regression tests. Deliberately independent of student algorithms."""
import contextlib
import hashlib
import io
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tarfile
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import lab


class ManifestTests(unittest.TestCase):
    def test_all_stages_have_real_files_and_lecture_mapping(self):
        stages = lab.load_stages()
        self.assertEqual(len(stages), len({s["id"] for s in stages}))
        self.assertEqual({s["id"].split(".")[0] for s in stages}, {"pa0", "pa1", "pa2", "pa3", "pa4"})
        for stage in stages:
            self.assertTrue(stage["acceptance"])
            for filename in stage["files"]:
                if Path(filename).parts[0] not in lab.INTRODUCED or (ROOT / Path(filename).parts[0]).is_dir():
                    self.assertTrue((ROOT / filename).is_file(), filename)
            for chapter in stage["lecture"]:
                self.assertRegex(chapter, r"^[0-4]\.\d+$")

    def test_lock_is_pinned_and_pa0_projects_present(self):
        lock = json.loads((ROOT / "upstream.lock.json").read_text())
        self.assertRegex(lock["course"]["commit"], r"^[0-9a-f]{40}$")
        self.assertEqual(set(lab.PROJECTS), {p["name"] for p in lock["projects"]})
        for project in lock["projects"]:
            self.assertRegex(project["commit"], r"^[0-9a-f]{40}$")
            self.assertRegex(project["sha256"], r"^[0-9a-f]{64}$")
            if project["name"] in ("nemu", "abstract-machine", "fceux-am"):
                self.assertTrue((ROOT / project["path"]).is_dir())

    def test_unknown_stage_is_an_error(self):
        with self.assertRaises(ValueError):
            lab.stage_by_id("pa100")

    def test_manual_check_does_not_claim_success(self):
        with contextlib.redirect_stdout(io.StringIO()) as out:
            self.assertEqual(lab.check("pa4.preempt"), 2)
        self.assertIn("NOT VERIFIED", out.getvalue())


class EnvironmentTests(unittest.TestCase):
    def test_environment_overrides_stale_exports_without_mutating_parent(self):
        with patch.dict(os.environ, {"AM_HOME": "/stale", "NAVY_HOME": "/stale"}):
            env = lab.environment()
            self.assertEqual(env["AM_HOME"], str(ROOT / "abstract-machine"))
            self.assertEqual(os.environ["AM_HOME"], "/stale")

    def test_paths_with_shell_quotes_are_escaped(self):
        stages = lab.load_stages()
        with patch.object(lab, "ROOT", Path("/tmp/student's project")), patch.object(lab, "load_stages", return_value=stages):
            with contextlib.redirect_stdout(io.StringIO()) as out:
                self.assertEqual(lab.main(["env"]), 0)
            result = subprocess.run(["bash", "-c", out.getvalue() + '\nprintf "%s" "$AM_HOME"'],
                                    text=True, capture_output=True, check=True)
            self.assertEqual(result.stdout, "/tmp/student's project/abstract-machine")

    def test_existing_config_is_not_replaced(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "nemu").mkdir()
            config = root / "nemu/.config"
            config.write_text('CONFIG_ISA="x86"\n')
            with patch.object(lab, "ROOT", root), patch.object(lab.subprocess, "run") as run:
                with self.assertRaises(ValueError):
                    lab.configure("pa1")
                self.assertEqual(config.read_text(), 'CONFIG_ISA="x86"\n')
                run.assert_not_called()
                lab.configure("pa2", force=True)
                self.assertIn("--defconfig=", run.call_args.kwargs["input"])
                self.assertIn("--syncconfig", run.call_args.kwargs["input"])

    def test_selected_riscv64_is_not_rejected_or_reconfigured(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "nemu").mkdir()
            config = 'CONFIG_ISA="riscv64"\nCONFIG_TARGET_NATIVE_ELF=y\n'
            (root / "nemu/.config").write_text(config)
            with patch.object(lab, "ROOT", root), patch.object(lab, "make") as make:
                lab.build("nemu")
                make.assert_called_once_with("nemu")
            self.assertEqual((root / "nemu/.config").read_text(), config)

    def test_historical_init_does_not_write_shell_configuration(self):
        with tempfile.TemporaryDirectory() as tmp:
            bashrc = Path(tmp) / ".bashrc"
            bashrc.write_text("# do not edit\n")
            env = {**os.environ, "HOME": tmp, "SHELL": "/bin/bash"}
            result = subprocess.run(["bash", str(ROOT / "init.sh"), "nemu"], cwd="/tmp",
                                    env=env, text=True, capture_output=True, check=True)
            self.assertIn("KEEP nemu", result.stdout)
            self.assertEqual(bashrc.read_text(), "# do not edit\n")
            self.assertFalse((Path(tmp) / ".zshrc").exists())


class FetchTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        self.archive = self.root / "fixture.tar.gz"
        payload = b"upstream\n"
        with tarfile.open(self.archive, "w:gz") as tar:
            info = tarfile.TarInfo("source-commit/file.txt")
            info.size = len(payload)
            tar.addfile(info, io.BytesIO(payload))
        self.project = {"name": "nemu", "path": "nemu", "repository": "example/nemu",
                        "commit": "a" * 40, "sha256": hashlib.sha256(self.archive.read_bytes()).hexdigest()}
        self.save_lock()

    def save_lock(self):
        (self.root / "upstream.lock.json").write_text(json.dumps({"projects": [self.project]}))

    def response(self, *args, **kwargs):
        return self.archive.open("rb")

    def test_missing_project_restored(self):
        with patch.object(lab, "ROOT", self.root), patch.object(lab.urllib.request, "urlopen", self.response):
            lab.fetch("nemu")
        self.assertEqual((self.root / "nemu/file.txt").read_text(), "upstream\n")

    def test_pa0_initialization_fetches_only_requested_project_and_am_dependency(self):
        projects = [{**self.project, "name": name, "path": name,
                     "repository": "example/" + name, "patches_applied": True}
                    for name in ("nemu", "abstract-machine", "fceux-am")]
        (self.root / "upstream.lock.json").write_text(json.dumps({"projects": projects}))
        with patch.object(lab, "ROOT", self.root), patch.object(lab.urllib.request, "urlopen", side_effect=self.response) as download:
            lab.fetch("nemu")
            self.assertTrue((self.root / "nemu/file.txt").is_file())
            self.assertFalse((self.root / "abstract-machine").exists())
            self.assertFalse((self.root / "fceux-am").exists())
            lab.fetch("abstract-machine")
            self.assertTrue((self.root / "abstract-machine/file.txt").is_file())
            self.assertTrue((self.root / "fceux-am/file.txt").is_file())
            self.assertEqual(download.call_count, 3)
            for name in ("nemu", "abstract-machine", "fceux-am"):
                self.assertFalse((self.root / name / ".git").exists())
                (self.root / name / "file.txt").write_text("student changes")
            lab.fetch("nemu")
            lab.fetch("abstract-machine")
            self.assertEqual(download.call_count, 3)
            for name in ("nemu", "abstract-machine", "fceux-am"):
                self.assertEqual((self.root / name / "file.txt").read_text(), "student changes")
            for name in ("am-kernels", "nanos-lite", "navy-apps"):
                self.assertFalse((self.root / name).exists())

    def test_patched_mirror_snapshot_does_not_apply_upstream_patch_twice(self):
        self.project["patches_applied"] = True
        self.save_lock()
        (self.root / "patches").mkdir()
        (self.root / "patches/nemu.patch").write_text("invalid if applied twice")
        with patch.object(lab, "ROOT", self.root), patch.object(lab.urllib.request, "urlopen", self.response), patch.object(lab, "run") as run:
            lab.fetch("nemu")
        run.assert_not_called()
        self.assertEqual((self.root / "nemu/file.txt").read_text(), "upstream\n")

    def test_existing_student_work_never_overwritten(self):
        (self.root / "nemu").mkdir()
        (self.root / "nemu/file.txt").write_text("student changes")
        with patch.object(lab, "ROOT", self.root), patch.object(lab.urllib.request, "urlopen") as download:
            lab.fetch("nemu")
            download.assert_not_called()
        self.assertEqual((self.root / "nemu/file.txt").read_text(), "student changes")

    def test_bad_checksum_leaves_destination_absent(self):
        self.project["sha256"] = "0" * 64
        self.save_lock()
        with patch.object(lab, "ROOT", self.root), patch.object(lab.urllib.request, "urlopen", self.response):
            with self.assertRaisesRegex(ValueError, "SHA256"):
                lab.fetch("nemu")
        self.assertFalse((self.root / "nemu").exists())

    @unittest.skipUnless(shutil.which("patch"), "requires patch")
    def test_workspace_patch_applied_before_install(self):
        (self.root / "patches").mkdir()
        (self.root / "patches/nemu.patch").write_text(
            "--- a/file.txt\n+++ b/file.txt\n@@ -1 +1 @@\n-upstream\n+adapted\n")
        with patch.object(lab, "ROOT", self.root), patch.object(lab.urllib.request, "urlopen", self.response):
            lab.fetch("nemu")
        self.assertEqual((self.root / "nemu/file.txt").read_text(), "adapted\n")

    def test_network_failure_leaves_destination_absent(self):
        with patch.object(lab, "ROOT", self.root), patch.object(lab.urllib.request, "urlopen", side_effect=OSError("offline")):
            with self.assertRaises(OSError):
                lab.fetch("nemu")
        self.assertFalse((self.root / "nemu").exists())


class CpuCheckTests(unittest.TestCase):
    def run_case(self, output, returncode=0):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        root = Path(tmp.name)
        sources = root / "am-kernels/tests/cpu-tests/tests"
        sources.mkdir(parents=True)
        (sources / "dummy.c").write_text("int main(void) {return 0;}\n")
        calls = []
        def fake_run(args, **kwargs):
            calls.append(args)
            return subprocess.CompletedProcess(args, returncode, stdout=output)
        with patch.object(lab, "ROOT", root), patch.object(lab, "build"), patch.object(lab, "run", fake_run):
            result = lab.check_cpu("dummy")
        return result, calls

    def test_eof_or_quit_is_not_a_test_pass(self):
        result, calls = self.run_case("Welcome to NEMU\n(nemu) q\n")
        self.assertEqual(result, 1)
        self.assertIn("--batch", calls[-1])

    def test_explicit_good_trap_is_required(self):
        result, calls = self.run_case("nemu: HIT GOOD TRAP at pc = 0x80000000")
        self.assertEqual(result, 0)

    def test_empty_suite_is_not_a_pass(self):
        with tempfile.TemporaryDirectory() as tmp:
            (Path(tmp) / "am-kernels").mkdir()
            with patch.object(lab, "ROOT", Path(tmp)), patch.object(lab, "build"):
                with self.assertRaisesRegex(ValueError, "empty suite"):
                    lab.check_cpu()

    def test_bad_trap_is_not_a_pass(self):
        result, calls = self.run_case("nemu: HIT BAD TRAP")
        self.assertEqual(result, 1)


@unittest.skipUnless(shutil.which("gcc"), "requires gcc")
class DispatchTests(unittest.TestCase):
    def test_whitespace_routing_and_argument_ownership(self):
        with tempfile.TemporaryDirectory() as tmp:
            temp = Path(tmp)
            (temp / "generated").mkdir()
            (temp / "generated/autoconf.h").write_text("#define CONFIG_MBASE 0x80000000\n#define CONFIG_MSIZE 0x08000000\n")
            output = temp / "dispatch-driver"
            subprocess.run(["gcc", "-std=gnu11", "-Wall", "-I" + str(temp),
                            "-I" + str(ROOT / "nemu/include"), "-I" + str(ROOT / "nemu/src/monitor/sdb"),
                            str(ROOT / "tests/dispatch-driver.c"), str(ROOT / "nemu/src/monitor/sdb/command.c"),
                            "-o", str(output)], check=True)
            result = subprocess.run([output], check=True, capture_output=True, text=True)
            self.assertIn("DISPATCH_OK", result.stdout)


if __name__ == "__main__":
    unittest.main()
