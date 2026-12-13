"""GPU sync and SDL error-handling regressions, without a desktop or ROM."""
import os
from pathlib import Path
import resource
import shlex
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


def disable_core():
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))


@unittest.skipUnless(
    shutil.which("gcc") and shutil.which("sdl2-config")
    and (ROOT / "abstract-machine/am/src/native/ioe/gpu.c").is_file(),
    "native AM, GCC and SDL development files are required",
)
class NativeGpuTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        temp = tempfile.TemporaryDirectory(prefix="ics-native-gpu-test-")
        cls.addClassCleanup(temp.cleanup)
        cls.binary = Path(temp.name) / "gpu-test"
        flags = shlex.split(subprocess.check_output(["sdl2-config", "--cflags"], text=True))
        result = subprocess.run([
            "gcc", "-std=gnu11", "-Wall", "-Werror", *flags,
            '-DARCH_H="arch/native.h"',
            "-I" + str(ROOT / "abstract-machine/am/include"),
            str(ROOT / "tests/native-gpu-driver.c"),
            str(ROOT / "abstract-machine/am/src/native/ioe/gpu.c"),
            "-o", str(cls.binary), "-lm",
        ], text=True, capture_output=True, timeout=90)
        if result.returncode:
            raise AssertionError(result.stdout + result.stderr)

    def test_sync_only_write_presents_and_no_timer_renders(self):
        env = {k: v for k, v in os.environ.items() if k != "GPU_TEST_WINDOW_FAIL"}
        result = subprocess.run([self.binary], env=env, text=True, capture_output=True,
                                preexec_fn=disable_core, timeout=10)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("NATIVE_GPU_SYNC_OK", result.stdout)

    def test_window_creation_failure_has_useful_error(self):
        result = subprocess.run([self.binary], env={**os.environ, "GPU_TEST_WINDOW_FAIL": "1"},
                                text=True, capture_output=True, preexec_fn=disable_core, timeout=10)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("SDL_CreateWindow failed: test window unavailable", result.stderr)


if __name__ == "__main__":
    unittest.main()
