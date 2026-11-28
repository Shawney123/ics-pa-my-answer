"""Selection must propagate without editing student code or guessing an ISA."""
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import architectures as arch
import clangd
import lab


class ArchitectureTests(unittest.TestCase):
    def test_all_nemu_isas_have_matching_am_and_navy_routes(self):
        for isa, item in arch.ARCHITECTURES.items():
            with self.subTest(isa=isa):
                self.assertTrue((ROOT / f"abstract-machine/scripts/{item.am}.mk").is_file())
                self.assertTrue((ROOT / f"abstract-machine/am/include/{item.am_header}").is_file())
                if (ROOT / "navy-apps").is_dir():
                    self.assertTrue((ROOT / f"navy-apps/scripts/{isa}.mk").is_file())
                self.assertTrue((ROOT / f"nemu/src/isa/{isa}/inst.c").is_file())
                flags = [arg for _, *args in clangd.targets(item) for arg in args]
                self.assertIn("ARCH=" + item.am, flags)
                self.assertIn("ISA=" + isa, flags)
                self.assertIn(f"nemu/src/isa/{isa}/inst.c", clangd.check_files(item))

    def test_profiles_keep_device_selection_separate_from_isa(self):
        for isa, item in arch.ARCHITECTURES.items():
            for profile in lab.PROFILES:
                with self.subTest(isa=isa, profile=profile):
                    text = arch.preset(profile, isa)
                    self.assertIn(f"CONFIG_{item.config_symbol}=y", text)
                    self.assertIn("CONFIG_TARGET_NATIVE_ELF=y", text)
                    self.assertEqual("CONFIG_RV64=y" in text, isa == "riscv64")
                    self.assertEqual("CONFIG_DEVICE=y" in text, profile != "pa1")
                    self.assertEqual("CONFIG_VGA_SHOW_SCREEN=y" in text, profile == "pa2")

    def test_menuconfig_changes_drive_all_generic_build_targets(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "nemu").mkdir()
            for isa, item in arch.ARCHITECTURES.items():
                with self.subTest(isa=isa):
                    (root / "nemu/.config").write_text(f'CONFIG_ISA="{isa}"\nCONFIG_ENGINE="interpreter"\nCONFIG_TARGET_NATIVE_ELF=y\n')
                    self.assertEqual(arch.binary(root).name, isa + "-nemu-interpreter")
                    with patch.object(lab, "ROOT", root), patch.object(lab, "make") as make:
                        # Script validation uses the project itself; separately
                        # check that selection is based on this temporary config.
                        self.assertEqual(arch.selected(lab.ROOT).isa, isa)
                        lab.build("nemu")
                        make.assert_called_once_with("nemu")

    def test_am_and_navy_follow_config_and_native_override_is_explicit(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            for name in ("abstract-machine/scripts/x86-nemu.mk", "abstract-machine/scripts/native.mk",
                         "navy-apps/scripts/x86.mk"):
                path = root / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.touch()
            (root / "nanos-lite").mkdir()
            with patch.object(lab, "ROOT", root), patch.object(lab, "selected", return_value=arch.ARCHITECTURES["x86"]), patch.object(lab, "make") as make:
                lab.build("am")
                make.assert_called_with("tests/am-smoke", "ARCH=x86-nemu")
                lab.build("nanos")
                make.assert_called_with("nanos-lite", "ARCH=x86-nemu")
                lab.build("navy-dummy")
                make.assert_called_with("navy-apps/tests/dummy", "ISA=x86")
                lab.build("am", "native")
                make.assert_called_with("tests/am-smoke", "ARCH=native")
                with self.assertRaisesRegex(ValueError, "conflicts"):
                    lab.build("am-native", "x86-nemu")
                with self.assertRaisesRegex(ValueError, "Unknown AM ARCH"):
                    lab.build("am", "../isa/riscv")

    def test_unknown_isa_and_non_executable_are_not_silently_run(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "nemu").mkdir()
            config = root / "nemu/.config"
            config.write_text('CONFIG_ISA="unknown"\n')
            with self.assertRaisesRegex(ValueError, "Unsupported"):
                arch.selected(root)
            config.write_text('CONFIG_ISA="x86"\nCONFIG_TARGET_SHARE=y\n')
            with self.assertRaisesRegex(ValueError, "Executable"):
                arch.binary(root)

    def test_stage_navigation_maps_cpu_and_am_sources_to_selected_isa(self):
        for isa, item in arch.ARCHITECTURES.items():
            with self.subTest(isa=isa), patch.object(lab, "selected", return_value=item):
                for stage in lab.load_stages():
                    for filename in stage["files"]:
                        if Path(filename).parts[0] not in lab.INTRODUCED or (ROOT / Path(filename).parts[0]).is_dir():
                            self.assertTrue((ROOT / filename).is_file(), filename)
                cpu = lab.stage_by_id("pa2.cpu")
                self.assertIn(f"nemu/src/isa/{isa}/inst.c", cpu["files"])

    def test_llvm_unsupported_guest_fails_without_replacing_database(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            config = root / "nemu/include/generated/autoconf.h"
            config.parent.mkdir(parents=True)
            config.touch()
            (root / "nemu/.config").write_text('CONFIG_ISA="loongarch32r"\n')
            database = root / "compile_commands.json"
            database.write_text("preserved database")
            with self.assertRaisesRegex(ValueError, "host-only"):
                clangd.generate(root, {})
            self.assertEqual(database.read_text(), "preserved database")
            self.assertEqual(clangd.targets(arch.selected(root), True),
                             (("tests/am-smoke", "ARCH=native"), ("nemu",), ("nemu/tools/gen-expr",),
                              ("fceux-am", "ARCH=native", "archive")))


if __name__ == "__main__":
    unittest.main()
