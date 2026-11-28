"""A clean baseline must preserve source, omit ignored output and have no old log."""
import contextlib
import io
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from export import snapshot


def git(root, *args):
    return subprocess.check_output(["git", *args], cwd=root, text=True).strip()


class ExportTests(unittest.TestCase):
    def test_source_export_and_offline_clone_have_exactly_one_new_commit(self):
        with tempfile.TemporaryDirectory() as tmp:
            parent = Path(tmp)
            source, destination = parent / "source", parent / "clean"
            source.mkdir()
            subprocess.run(["git", "init", "-q", str(source)], check=True)
            (source / ".gitignore").write_text("build/\n")
            (source / "LICENSE").write_text("Original license preserved\n")
            (source / "student.c").write_text("old source\n")
            subprocess.run(["git", "add", "."], cwd=source, check=True)
            subprocess.run(["git", "-c", "user.name=Old Author", "-c", "user.email=old@example.invalid",
                            "commit", "-qm", "upstream history"], cwd=source, check=True)
            old = git(source, "rev-parse", "HEAD")
            (source / "student.c").write_text("student changes must survive\n")
            (source / "new.c").write_text("untracked source must survive\n")
            (source / "build").mkdir()
            (source / "build/output").write_text("ignored output\n")
            bundle = parent / "clean.bundle"
            with contextlib.redirect_stdout(io.StringIO()):
                snapshot(source, destination, bundle)
            self.assertEqual(git(destination, "rev-list", "--count", "HEAD"), "1")
            self.assertNotEqual(git(destination, "rev-parse", "HEAD"), old)
            self.assertEqual(git(destination, "status", "--porcelain"), "")
            self.assertEqual(git(destination, "remote"), "")
            self.assertEqual((destination / "student.c").read_text(), (source / "student.c").read_text())
            self.assertTrue((destination / "new.c").is_file())
            self.assertEqual((destination / "LICENSE").read_text(), (source / "LICENSE").read_text())
            self.assertFalse((destination / "build").exists())
            self.assertEqual(git(source, "rev-parse", "HEAD"), old)
            clone = parent / "clone"
            subprocess.run(["git", "clone", "-q", str(bundle), str(clone)], check=True)
            self.assertEqual(git(clone, "rev-list", "--count", "HEAD"), "1")
            self.assertEqual((clone / "student.c").read_text(), (source / "student.c").read_text())

    def test_existing_or_nested_destination_is_never_overwritten(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            existing = root / "exists"
            existing.mkdir()
            for destination in (existing, root / "child", root.parent):
                with self.subTest(destination=destination):
                    with self.assertRaises(ValueError):
                        snapshot(root, destination)


if __name__ == "__main__":
    unittest.main()
