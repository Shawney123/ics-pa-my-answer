"""Stage acquisition, optional editor projects, and self-study side effects."""
import contextlib
import io
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
import lab
import clangd
from architectures import ARCHITECTURES


class StagingTests(unittest.TestCase):
    def test_future_builds_explain_when_and_how_to_fetch(self):
        with tempfile.TemporaryDirectory() as tmp, patch.object(lab, 'ROOT', Path(tmp)):
            for target, project in [('nanos','nanos-lite'), ('navy-dummy','navy-apps')]:
                with self.subTest(target=target), self.assertRaisesRegex(ValueError, '3.3.*bash init.sh '+project):
                    lab.build(target)
            with self.assertRaisesRegex(ValueError, '1.1.*bash init.sh am-kernels'):
                lab.check_cpu()

    def test_configuring_before_pa0_acquisition_explains_initialization(self):
        with tempfile.TemporaryDirectory() as tmp, patch.object(lab, 'ROOT', Path(tmp)):
            with self.assertRaisesRegex(ValueError, '0.6.*bash init.sh nemu'):
                lab.configure('pa1')

    def test_optional_editor_projects_follow_installed_directories(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            for path, *_ in clangd.targets(ARCHITECTURES['riscv32']):
                installed = clangd.available(root,path)
                self.assertEqual(installed, Path(path).parts[0] not in clangd.OPTIONAL_PROJECTS)
            (root/'am-kernels').mkdir()
            self.assertTrue(clangd.available(root,'am-kernels/tests/am-tests'))
            self.assertFalse(clangd.available(root,'navy-apps/apps/nterm'))
            (root/'nanos-lite').mkdir()
            self.assertFalse(clangd.available(root,'nanos-lite'))
            (root/'navy-apps/libs/libc/include').mkdir(parents=True)
            (root/'navy-apps/libs/libc/include/elf.h').touch()
            self.assertTrue(clangd.available(root,'nanos-lite'))

    def test_pa0_guest_headers_do_not_fetch_future_projects(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            paths = ['abstract-machine/klib/src/string.c','nemu/src/monitor/sdb/expr.c','tests/am-smoke/main.c']
            commands = {str(root/p): {'directory':str(root), 'file':str(root/p),
                        'arguments':['gcc','-c',str(root/p)]} for p in paths}
            guest = dict(commands[str(root/paths[0])])
            guest['arguments'] = ['cross-gcc','-DGUEST','-c',str(root/paths[0])]
            with patch.object(clangd,'read_target',return_value=[guest]) as read:
                clangd.add_guest_headers(root,{},ARCHITECTURES['riscv32'],commands)
            self.assertEqual(read.call_args.args[2], 'tests/am-smoke')
            self.assertIn('-DGUEST',commands[str(root/'abstract-machine/am/include/arch/riscv.h')]['arguments'])

    def test_no_automatic_course_recording_hooks(self):
        root_make = (ROOT/'Makefile').read_text()
        native = (ROOT/'nemu/scripts/native.mk').read_text()
        init = (ROOT/'init.sh').read_text()
        for text in (root_make,native,init):
            for forbidden in ('git add','git commit','git push','STUID','STUNAME','tracer-ysyx','make submit'):
                self.assertNotIn(forbidden,text)
        self.assertNotIn('$(call git_commit',native)


if __name__ == '__main__':
    unittest.main()
