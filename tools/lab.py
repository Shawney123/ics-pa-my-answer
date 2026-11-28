"""Host-side workflow; no course solutions and no implicit package installation."""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import resource
from pathlib import Path
import shlex
import shutil
import subprocess
import sys
import tarfile
import tempfile
import urllib.request

from architectures import ARCHITECTURES, binary, config_values, preset, selected

ROOT = Path(__file__).resolve().parents[1]
PROFILES = ("pa1", "pa2-headless", "pa2")
INTRODUCED = {"am-kernels": "1.1 (PA1)", "nanos-lite": "3.3 (PA3)", "navy-apps": "3.3 (PA3)"}
PROJECTS = ("nemu", "abstract-machine", "am-kernels", "nanos-lite", "navy-apps", "fceux-am", "newlib", "compiler-rt")


def environment():
    """Always use this workspace, never an old absolute path in .bashrc/.zshrc."""
    env = os.environ.copy()
    env.update(NEMU_HOME=str(ROOT / "nemu"), AM_HOME=str(ROOT / "abstract-machine"),
               NAVY_HOME=str(ROOT / "navy-apps"))
    return env


def run(args, *, cwd=ROOT, capture=False, timeout=180):
    print("+ " + shlex.join(map(str, args)), flush=True)
    return subprocess.run(list(map(str, args)), cwd=cwd, env=environment(), check=True,
                          text=True, stdout=subprocess.PIPE if capture else None,
                          stderr=subprocess.STDOUT if capture else None, timeout=timeout)


def require_project(name):
    if not (ROOT / name).is_dir():
        chapter = INTRODUCED.get(name, "0.6 (PA0)")
        raise ValueError(f"{name} is not installed yet (lecture {chapter}); run bash init.sh {name}")


def make(path, *args):
    project = Path(path).parts[0]
    if project in PROJECTS:
        require_project(project)
    return run(["make", "--no-print-directory", "-C", ROOT / path,
                f"-j{min(os.cpu_count() or 2, 8)}", *args])


def load_stages():
    stages = json.loads((ROOT / "docs/stages.json").read_text())["stages"]
    arch = selected(ROOT)
    for stage in stages:
        stage["files"] = [path.replace("nemu/src/isa/riscv32/", f"nemu/src/isa/{arch.isa}/")
                          .replace("abstract-machine/am/src/riscv/nemu/", f"abstract-machine/am/src/{arch.am_source}/nemu/")
                          .replace("abstract-machine/am/include/arch/riscv.h", "abstract-machine/am/include/" + arch.am_header)
                          for path in stage["files"]]
    return stages


def stage_by_id(name):
    for stage in load_stages():
        if stage["id"] == name:
            return stage
    raise ValueError(f"Unknown stage {name!r}; run ./lab stages")


def doctor():
    required = ["gcc", "g++", "make", "git", "python3", "flex", "bison", "pkg-config", "patch"]
    failures = []
    print("Host:", os.uname().sysname, os.uname().machine)
    for tool in required:
        path = shutil.which(tool)
        print(f"{'OK' if path else 'MISSING':7} {tool}: {path or '-'}")
        if not path:
            failures.append(tool)
    # Compile and link probes catch missing headers/libraries, not just commands.
    probes = {
        "readline": ('#include <stdio.h>\n#include <readline/readline.h>\nint main(void){rl_initialize();return 0;}\n', ["-lreadline"]),
        "ncurses": ('#include <ncurses.h>\nint main(void){return tigetnum("colors")==123;}\n', ["-lncurses"]),
        "capstone": (f'#include <capstone/capstone.h>\nint main(void){{csh h;return cs_open({selected(ROOT).capstone_arch},{selected(ROOT).capstone_mode},&h);}}\n', ["-lcapstone"]),
    }
    if selected(ROOT).isa == "loongarch32r":
        probes["capstone"] = ('#include <capstone/capstone.h>\nint main(void){return cs_version(0,0)==0;}\n', ["-lcapstone"])
        print("LoongArch32r: system Capstone 5 uses labelled raw-word itrace; see docs/architectures.md")
    if shutil.which("gcc"):
        with tempfile.TemporaryDirectory(prefix="ics-doctor-") as tmp:
            for name, (source, flags) in probes.items():
                result = subprocess.run(["gcc", "-x", "c", "-", "-o", tmp + "/probe", *flags],
                                        input=source, text=True, capture_output=True)
                print(f"{'OK' if result.returncode == 0 else 'MISSING':7} {name} headers + library")
                if result.returncode:
                    failures.append(name)
                    print(result.stderr.strip())
    if shutil.which("sdl2-config"):
        print("OK      SDL2:", subprocess.check_output(["sdl2-config", "--version"], text=True).strip())
    else:
        failures.append("sdl2-compat")
        print("MISSING SDL2: install sdl2-compat")
    arch = selected(ROOT)
    print("Selected guest:", arch.isa, "/ AM:", arch.am)
    prefix = os.environ.get("CROSS_COMPILE", arch.cross_prefix)
    for suffix in ("gcc", "g++", "ld", "objcopy", "objdump", "readelf"):
        name = prefix + suffix
        ok = bool(shutil.which(name))
        print(f"{'OK' if ok else 'MISSING':7} {name}")
        if not ok:
            failures.append(name)
    if shutil.which(prefix + "gcc"):
        with tempfile.TemporaryDirectory(prefix="ics-guest-probe-") as tmp:
            result = subprocess.run([prefix + "gcc", *arch.probe_flags, "-x", "c", "-", "-c", "-o", tmp + "/probe.o"],
                                    input="#include <stdint.h>\nuint32_t value;\n", text=True, capture_output=True)
            print(f"{'OK' if result.returncode == 0 else 'MISSING':7} freestanding {arch.isa} stdint headers")
            if result.returncode:
                failures.append(arch.isa + " compiler headers")
                print(result.stderr.strip())
    print("GUI:", "available (not tested)" if os.environ.get("DISPLAY") or os.environ.get("WAYLAND_DISPLAY") else "not detected; headless smoke still works")
    if failures:
        print("See docs/arch-linux.md. No packages or shell configuration were changed.")
        return 1
    print("Dependency probes passed; this is NOT a PA completion check.")
    return 0


def fetch(name):
    """Restore only absent source trees. Never reset a student's existing work."""
    if name == "all":
        for project in PROJECTS:
            fetch(project)
        return
    lock = json.loads((ROOT / "upstream.lock.json").read_text())
    selected = [p for p in lock["projects"] if p["name"] == name]
    if not selected:
        raise ValueError(f"Project {name!r} is not present in upstream.lock.json")
    for project in selected:
        dest = ROOT / project["path"]
        if dest.exists():
            print(f"KEEP {project['path']} (exists; never overwritten)")
            continue
        url = f"https://codeload.github.com/{project['repository']}/tar.gz/{project['commit']}"
        with tempfile.TemporaryDirectory(prefix="ics-fetch-") as tmp:
            archive = Path(tmp) / "source.tar.gz"
            print("Fetching", project["name"], project["commit"], flush=True)
            # urllib verifies TLS certificates. A failed download is not retried forever.
            with urllib.request.urlopen(url, timeout=40) as response, archive.open("wb") as out:
                shutil.copyfileobj(response, out)
            if hashlib.sha256(archive.read_bytes()).hexdigest() != project["sha256"]:
                raise ValueError("Archive SHA256 mismatch; destination left untouched")
            unpack = Path(tmp) / "source"
            with tarfile.open(archive) as tar:
                tar.extractall(unpack, filter="data")
            trees = list(unpack.iterdir())
            if len(trees) != 1 or not trees[0].is_dir():
                raise ValueError("Unexpected source archive layout")
            patch = ROOT / "patches" / (name + ".patch")
            if patch.exists() and not project.get("patches_applied", False):
                run(["patch", "--batch", "-p1", "-i", patch], cwd=trees[0])
            dest.parent.mkdir(parents=True, exist_ok=True)
            # copytree rolls across filesystems; move/rename(/tmp, /home) need not work.
            with tempfile.TemporaryDirectory(prefix=".ics-fetch-", dir=dest.parent) as staging:
                prepared = Path(staging) / "ready"
                shutil.copytree(trees[0], prepared)
                prepared.rename(dest)
            print("READY", project["path"])
    # Dependencies are explicit, versioned, and included by the historical init names.
    if name == "abstract-machine":
        fetch("fceux-am")
    if name == "navy-apps":
        fetch("newlib")
        fetch("compiler-rt")


def configure(profile, force=False, isa=None):
    require_project("nemu")
    config = ROOT / "nemu/.config"
    if config.exists() and not force:
        raise ValueError("nemu/.config exists; preserved. Use menuconfig, or configure PROFILE --isa ISA --force to replace it.")
    isa = isa or selected(ROOT).isa
    # Feed a generated preset to the existing Kconfig rules. No growing matrix
    # of duplicated defconfigs and no need to patch upstream NEMU to add ISAs.
    with tempfile.TemporaryDirectory(prefix="ics-configure-") as tmp:
        path = Path(tmp) / "preset"
        path.write_text(preset(profile, isa))
        makefile = ("include Makefile\n.PHONY: lab-configure\n"
                    "lab-configure: $(CONF) $(FIXDEP)\n"
                    f"\t$(CONF) --defconfig={shlex.quote(str(path))} $(Kconfig)\n"
                    "\t$(CONF) --syncconfig $(Kconfig)\n")
        subprocess.run(["make", "--no-print-directory", "-C", str(ROOT / "nemu"),
                        "-f", "-", "lab-configure"], input=makefile, text=True,
                       env=environment(), check=True, timeout=180)
    print(f"Selected {isa}: AM ARCH={ARCHITECTURES[isa].am}, Navy ISA={isa}")
    print("Run ./lab clangd after changing configuration.")


def architectures():
    current = selected(ROOT).isa
    for isa, arch in ARCHITECTURES.items():
        print(f"{'*' if isa == current else ' '} {isa:14} AM={arch.am:23} toolchain={arch.cross_prefix}gcc")
    print("* selected in nemu/.config (default riscv32 before first configuration)")
    print("Select: ./lab configure pa1 --isa x86 [--force], or ./lab menuconfig")
    print("Toolchain/ISA implementation availability varies; use ./lab doctor and ./lab smoke.")


def build(target, arch=None):
    if target == "nemu":
        if arch:
            raise ValueError("NEMU ISA comes from .config; use ./lab menuconfig or configure --isa")
        if not (ROOT / "nemu/.config").exists():
            configure("pa1")
        make("nemu")  # All upstream ISAs and build targets remain selectable.
        return
    aliases = {"am-native": ("am", "native"), "am-riscv32": ("am", "riscv32-nemu"),
               "nanos-native": ("nanos", "native"), "nanos-riscv32": ("nanos", "riscv32-nemu")}
    if target in aliases:
        target, alias_arch = aliases[target]
        if arch and arch != alias_arch:
            raise ValueError("--arch conflicts with explicit legacy target")
        arch = alias_arch
    if target in ("am", "nanos"):
        if target == "nanos":
            require_project("nanos-lite")
        arch = arch or selected(ROOT).am
        if target == "nanos" and arch != "native":
            require_project("navy-apps")  # guest ELF/libc headers, also introduced in 3.3
        if not (ROOT / "abstract-machine/scripts" / (arch + ".mk")).is_file() or "/" in arch:
            raise ValueError(f"Unknown AM ARCH {arch!r}; see abstract-machine/scripts/*.mk")
        make("tests/am-smoke" if target == "am" else "nanos-lite", "ARCH=" + arch)
    elif target == "navy-dummy":
        require_project("navy-apps")
        isa = arch or selected(ROOT).isa
        if not (ROOT / "navy-apps/scripts" / (isa + ".mk")).is_file() or "/" in isa:
            raise ValueError(f"Unknown Navy ISA {isa!r}")
        make("navy-apps/tests/dummy", "ISA=" + isa)
    else:
        raise ValueError(f"Unknown build target {target!r}")


def nemu_input(text, *, timeout=15):
    executable = binary(ROOT)
    if not executable.exists():
        raise ValueError("Build the selected NEMU ISA first: ./lab build")
    return subprocess.run([str(binary(ROOT))], input=text, text=True, cwd=ROOT / "nemu",
                          env=environment(), capture_output=True, timeout=timeout)


def smoke():
    """Only supplied infrastructure: 4 built-in instructions, native AM, shell IO."""
    build("nemu")
    result = run([binary(ROOT), "--batch"], cwd=ROOT / "nemu", capture=True, timeout=15)
    if "HIT GOOD TRAP" not in result.stdout:
        print(result.stdout)
        raise ValueError("NEMU did not execute its built-in image successfully")
    print(f"PASS {selected(ROOT).isa} NEMU built-in image (not a full ISA test)")
    result = nemu_input("  help q  \nunknown-command\nq\n")
    if result.returncode or "q - Exit NEMU" not in result.stdout or "Unknown command 'unknown-command'" not in result.stdout:
        print(result.stdout, result.stderr)
        raise ValueError("Debugger dispatch smoke failed")
    print("PASS debugger help / unknown command / q")
    build("am-native")
    native = ROOT / "tests/am-smoke/build/am-smoke-native.elf"
    result = run([native], capture=True, timeout=15)
    if "AM_SMOKE_OK" not in result.stdout:
        raise ValueError("Native AM smoke output missing")
    print("PASS native AM startup / putch / exit")
    build("am")
    print(f"PASS {selected(ROOT).am} ELF/bin build (not executed; requires PA2 CPU + klib)")
    print("Infrastructure smoke passed. Student PA algorithms are still exercises.")


def check_expr():
    """Link a driver against the actual student's NEMU objects, not a reference."""
    build("nemu")
    objects = sorted((ROOT / f"nemu/build/obj-{selected(ROOT).isa}-nemu-interpreter/src").rglob("*.o"))
    objects = [p for p in objects if p.name != "nemu-main.o"]
    if not objects:
        raise ValueError("NEMU objects missing")
    out = ROOT / "tests/build/expr-driver"
    out.parent.mkdir(parents=True, exist_ok=True)
    run(["g++", "-x", "c", "-std=gnu11", "-D__GUEST_ISA__=" + selected(ROOT).isa, "-I" + str(ROOT / "nemu/include"),
         "-I" + str(ROOT / "nemu/src/isa" / selected(ROOT).isa / "include"), ROOT / "tests/expr-driver.c",
         "-x", "none", *objects, "-lreadline", "-ldl", "-lSDL2", "-o", out])
    return run([out], cwd=ROOT / "nemu", timeout=15).returncode


def check_cpu(case=None):
    """Run real guest images in batch mode and require an explicit GOOD TRAP.

    Never accept 'q', EOF or an interactive monitor's zero exit code as a pass.
    Build each image separately to avoid racing on shared AM libraries/logs.
    """
    require_project("am-kernels")
    build("nemu")
    directory = ROOT / "am-kernels/tests/cpu-tests"
    sources = sorted((directory / "tests").glob("*.c"))
    if not sources:
        raise ValueError("No cpu-tests found; an empty suite is not a pass")
    if case is not None:
        sources = [p for p in sources if p.stem == case]
        if not sources:
            raise ValueError(f"Unknown cpu-test {case!r}")
    harness = directory / "build/lab-harness.mk"
    harness.parent.mkdir(parents=True, exist_ok=True)
    failures = 0
    for source in sources:
        harness.write_text(f"NAME = {source.stem}\nSRCS = tests/{source.name}\ninclude $(AM_HOME)/Makefile\n")
        log = directory / f"build/check-{source.stem}.log"
        try:
            result = run(["make", "--no-print-directory", "-s", "-C", directory,
                          "-f", harness, "ARCH=" + selected(ROOT).am, "image"], capture=True)
            image = directory / f"build/{source.stem}-{selected(ROOT).am}.bin"
            execution = run([binary(ROOT), "--batch", image], cwd=ROOT / "nemu", capture=True, timeout=30)
            log.write_text(result.stdout + execution.stdout)
            if "HIT GOOD TRAP" not in execution.stdout:
                raise ValueError("No GOOD TRAP marker (EOF/quit is not a test pass)")
            print("PASS", source.stem)
        except (subprocess.CalledProcessError, subprocess.TimeoutExpired, ValueError) as error:
            output = getattr(error, "stdout", "") or ""
            if isinstance(output, bytes):
                output = output.decode(errors="replace")
            log.write_text(output + "\n" + str(error))
            print(f"FAIL {source.stem}: see {log}")
            failures += 1
    print(f"CPU public tests: {len(sources) - failures} passed, {failures} failed")
    return 1 if failures else 0


def check(stage, case=None):
    stage_by_id(stage)
    if stage == "pa0":
        return smoke() or 0
    if stage == "pa1.expr":
        return check_expr()
    if stage == "pa2.cpu":
        return check_cpu(case)
    if stage == "pa2.klib":
        # Run with the real klib implementation forced on native; never host libc.
        out = ROOT / "tests/build/klib-driver"
        out.parent.mkdir(parents=True, exist_ok=True)
        run(["gcc", "-std=gnu11", "-fno-builtin", "-D__ISA_NATIVE__", "-D__NATIVE_USE_KLIB__",
             '-DARCH_H="arch/native.h"', "-I" + str(ROOT / "abstract-machine/am/include"),
             "-I" + str(ROOT / "abstract-machine/klib/include"),
             ROOT / "tests/klib-driver.c", ROOT / "abstract-machine/klib/src/string.c",
             ROOT / "abstract-machine/klib/src/stdio.c", "-o", out])
        run([out], timeout=15)
        return 0
    info = stage_by_id(stage)
    print("MANUAL / NOT VERIFIED:", info["title"])
    for criterion in info["acceptance"]:
        print(" -", criterion)
    print("See docs/roadmap.md. No pass is reported for an unautomated milestone.")
    return 2


def main(argv=None):
    parser = argparse.ArgumentParser(description="Computer systems lab workspace (selectable ISA)")
    sub = parser.add_subparsers(dest="action", required=True)
    sub.add_parser("doctor", help="check dependencies without changing the system")
    p = sub.add_parser("export", help="export a new repository with one initial commit, no upstream history")
    p.add_argument("destination", type=Path)
    p.add_argument("--bundle", type=Path, help="also write an offline-cloneable Git bundle")
    sub.add_parser("projects", help="show installed projects and the lecture that introduces each")
    sub.add_parser("arch", help="list available ISAs and show the selected one")
    sub.add_parser("menuconfig", help="open the original NEMU architecture/configuration menu")
    sub.add_parser("env", help="print bash/zsh-compatible exports")
    p = sub.add_parser("fetch", help="restore missing pinned upstream source; preserve existing work")
    p.add_argument("project", choices=(*PROJECTS, "all"))
    p = sub.add_parser("configure", help="select NEMU preset; existing config is protected")
    p.add_argument("profile", choices=PROFILES, nargs="?", default="pa1")
    p.add_argument("--force", action="store_true")
    p.add_argument("--isa", choices=tuple(ARCHITECTURES), help="guest ISA (defaults to current .config)")
    p = sub.add_parser("build", help="build without implementing student algorithms")
    p.add_argument("target", choices=["nemu", "am", "nanos", "am-native", "am-riscv32", "nanos-native", "nanos-riscv32", "navy-dummy"], nargs="?", default="nemu")
    p.add_argument("--arch", help="AM ARCH for am/nanos, or Navy ISA for navy-dummy")
    p = sub.add_parser("run", help="run NEMU; pass arbitrary NEMU flags after --")
    p.add_argument("args", nargs=argparse.REMAINDER)
    sub.add_parser("smoke", help="test supplied infrastructure, NOT course completion")
    p = sub.add_parser("clangd", help="generate host/selected-ISA compile commands for VS Code")
    p.add_argument("--check", action="store_true", help="also run clangd on representative PA source files")
    p.add_argument("--host-only", action="store_true", help="only index NEMU/native (e.g. for LLVM-unsupported loongarch32r)")
    sub.add_parser("test", help="run host workflow regression tests")
    sub.add_parser("stages", help="list lecture-mapped milestones")
    p = sub.add_parser("todo", help="show exercise entry points, no solutions")
    p.add_argument("stage", nargs="?")
    p = sub.add_parser("check", help="student acceptance test; manual milestones return 2")
    p.add_argument("stage", choices=[s["id"] for s in load_stages()])
    p.add_argument("--case", help="only for pa2.cpu: run one cpu-test, e.g. dummy")
    args = parser.parse_args(argv)
    # Exercise assertions should fail, not fill the workspace with core dumps.
    _, hard_core_limit = resource.getrlimit(resource.RLIMIT_CORE)
    resource.setrlimit(resource.RLIMIT_CORE, (0, hard_core_limit))
    try:
        if args.action == "env":
            for name in ("NEMU_HOME", "AM_HOME", "NAVY_HOME"):
                print(f"export {name}={shlex.quote(environment()[name])}")
        elif args.action == "export":
            from export import snapshot
            snapshot(ROOT, args.destination, args.bundle)
        elif args.action == "projects":
            for name in PROJECTS[:6]:
                print(f"{'READY' if (ROOT / name).is_dir() else 'LATER':5} {name:18} lecture {INTRODUCED.get(name, '0.6 (PA0)')}")
        elif args.action == "arch":
            architectures()
        elif args.action == "menuconfig":
            make("nemu", "menuconfig")
            print("Run ./lab clangd to refresh editor flags.")
        elif args.action == "doctor":
            return doctor()
        elif args.action == "fetch":
            fetch(args.project)
        elif args.action == "configure":
            configure(args.profile, args.force, args.isa)
        elif args.action == "build":
            build(args.target, args.arch)
        elif args.action == "run":
            build("nemu")
            return run([binary(ROOT), *(args.args[1:] if args.args[:1] == ["--"] else args.args)], cwd=ROOT / "nemu", timeout=None).returncode
        elif args.action == "smoke":
            smoke()
        elif args.action == "clangd":
            import clangd
            clangd.generate(ROOT, environment(), args.host_only)
            return clangd.check(ROOT, args.host_only) if args.check else 0
        elif args.action == "test":
            return run([sys.executable, "-m", "unittest", "discover", "-s", "tests", "-v"]).returncode
        elif args.action in ("stages", "todo"):
            stages = [stage_by_id(args.stage)] if getattr(args, "stage", None) else load_stages()
            for stage in stages:
                print(f"{stage['id']:19} {stage['title']}  [lecture {', '.join(stage['lecture'])}]")
                if args.action == "todo":
                    for path in stage["files"]:
                        project = Path(path).parts[0]
                        suffix = f" [fetch at {INTRODUCED[project]}]" if project in INTRODUCED and not (ROOT / project).is_dir() else ""
                        print("  ", path + suffix)
        elif args.action == "check":
            if args.case and args.stage != "pa2.cpu":
                raise ValueError("--case is only supported by pa2.cpu")
            return check(args.stage, args.case)
        return 0
    except subprocess.CalledProcessError as error:
        if error.stdout:
            print(error.stdout, file=sys.stderr)
        print(f"FAILED (exit {error.returncode}); no student solution has been filled in.", file=sys.stderr)
        return 1
    except (OSError, ValueError, subprocess.TimeoutExpired) as error:
        print(f"ERROR: {error}", file=sys.stderr)
        return 1
