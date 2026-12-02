"""Build an editor database from serial Make dry runs, without solving PA tasks."""
from __future__ import annotations

import json
from pathlib import Path
import re
import shlex
import shutil
import subprocess
import tempfile

from architectures import Architecture, selected

OPTIONAL_PROJECTS = {"fceux-am", "am-kernels", "nanos-lite", "navy-apps"}


def available(root: Path, path: str) -> bool:
    project = Path(path).parts[0]
    if project == "nanos-lite":
        # Its loader consumes Navy's ELF/libc headers. Between the two fetch
        # steps in 3.3, defer this guest target instead of inventing host flags.
        return (root / project).is_dir() and (root / "navy-apps/libs/libc/include/elf.h").is_file()
    return project not in OPTIONAL_PROJECTS or (root / project).is_dir()

# Later entries win for shared sources: native AM stays native, while klib and
# common headers follow the selected guest ISA. Never run optional app init rules.

def targets(arch: Architecture, host_only=False):
    if host_only:
        return (("tests/am-smoke", "ARCH=native"), ("nemu",), ("nemu/tools/gen-expr",),
                ("fceux-am", "ARCH=native", "archive"))
    return (
        ("tests/am-smoke", "ARCH=native"),
        ("nemu",),
        ("nemu/tools/gen-expr",),
        # FCEUX runs on native AM during PA0, before guest libc is available.
        ("fceux-am", "ARCH=native", "archive"),
        ("nanos-lite", "ARCH=" + arch.am, "HAS_NAVY="),
        ("am-kernels/tests/am-tests", "ARCH=" + arch.am),
        ("navy-apps/libs/libminiSDL", "ISA=" + arch.isa, "archive"),
        ("navy-apps/tests/dummy", "ISA=" + arch.isa),
        ("navy-apps/apps/nterm", "ISA=" + arch.isa),
        ("navy-apps/apps/nwm", "ISA=" + arch.isa),
    )


def check_files(arch: Architecture, host_only=False):
    files = (
        "nemu/src/monitor/sdb/commands.c",
        "nemu/src/monitor/sdb/expr.c",
        "nemu/src/monitor/sdb/lexer.c",
        f"nemu/src/isa/{arch.isa}/inst.c",
        "abstract-machine/klib/src/string.c",
        f"abstract-machine/am/src/{arch.am_source}/nemu/cte.c",
        "abstract-machine/am/src/native/platform.c",
        "abstract-machine/am/src/native/cte.c",
        "abstract-machine/am/src/native/ioe.c",
        "abstract-machine/am/src/native/ioe/gpu.c",
        "abstract-machine/am/src/native/ioe/input.c",
        "abstract-machine/am/include/am.h",
        "abstract-machine/am/include/amdev.h",
        "abstract-machine/am/src/native/mpe.c",
        "abstract-machine/am/src/platform/nemu/mpe.c",
        "fceux-am/src/emufile.cpp",
        "fceux-am/src/boards/108.cpp",
        "fceux-am/src/boards/h2288.cpp",
        "fceux-am/src/boards/inlnsf.cpp",
        "fceux-am/src/boards/gs-2004.cpp",
        "fceux-am/src/boards/F-15.cpp",
        "abstract-machine/am/include/" + arch.am_header,
        "am-kernels/tests/cpu-tests/tests/add.c",
        "nanos-lite/src/loader.c",
        "navy-apps/libs/libndl/NDL.c",
        "navy-apps/libs/libminiSDL/src/event.c",
        "navy-apps/apps/nterm/src/main.cpp",
    )
    if host_only:
        return tuple(path for path in files
                     if path.startswith(("nemu/", "fceux-am/", "abstract-machine/am/src/native/")))
    return files


DIRECTORY = re.compile(r"^make(?:\[\d+\])?: (Entering|Leaving) directory '(.*)'$")
COMPILER = re.compile(r"(?:[\w.+-]+-)?(?:gcc|g\+\+|clang|clang\+\+|cc|c\+\+)(?:-\d+)?$")
SUFFIXES = {".c", ".cc", ".cpp", ".cxx", ".C", ".s", ".S"}


def parse_commands(output: str, cwd: Path) -> list[dict]:
    """Decode shell quoting and recursive make cwd; never execute printed commands."""
    directories = [cwd.resolve()]
    entries = []
    for line in output.splitlines():
        match = DIRECTORY.match(line)
        if match:
            action, path = match.groups()
            if action == "Entering":
                directories.append(Path(path))
            elif len(directories) > 1 and directories[-1] == Path(path):
                directories.pop()
            else:
                raise ValueError(f"Unbalanced make directory message: {line}")
            continue
        try:
            args = shlex.split(line)
        except ValueError:
            continue  # Make also prints prose and quoted echo recipes.
        if not args or not COMPILER.fullmatch(Path(args[0]).name) or "-c" not in args:
            continue
        # These projects use a single compiler invocation per recipe line.
        if any(arg in {";", "&&", "||", "|", ">", "2>"} for arg in args):
            raise ValueError(f"Unsupported compound compile recipe: {line}")
        sources = [arg for i, arg in enumerate(args[1:], 1)
                   if not arg.startswith("-") and Path(arg).suffix in SUFFIXES
                   and args[i - 1] not in {"-o", "-include", "-imacros"}]
        if len(sources) != 1:
            raise ValueError(f"Expected one source file: {line}")
        directory = directories[-1]
        source = (directory / sources[0]).resolve()
        compiler = shutil.which(args[0])
        # Keep the driver basename: ccache/compiler wrappers can dispatch by argv[0].
        # Resolving g++ -> ccache would turn compiler flags into ccache options.
        args[0] = str(Path(compiler).absolute()) if compiler else args[0]
        entries.append({"directory": str(directory), "file": str(source), "arguments": args})
    if len(directories) != 1:
        raise ValueError("Incomplete make output: missing Leaving directory")
    return entries


def rebind(entry: dict, source: Path, *flags: str) -> dict:
    """Give standalone headers/harnesses the flags of their actual consumers."""
    args = list(entry["arguments"])
    old = Path(entry["file"])
    source_index = next(i for i, arg in enumerate(args)
                        if not arg.startswith("-")
                        and (Path(entry["directory"]) / arg).resolve() == old)
    args[source_index] = str(source)
    # Do not reuse the consumer's object output for a derived command.
    if "-o" in args:
        output = args.index("-o")
        del args[output:output + 2]
    args[1:1] = flags
    return {**entry, "file": str(source), "arguments": args}


def read_target(root: Path, env: dict, path: str, *flags: str, source=None) -> list[dict]:
    print(f"clangd: reading {path} {' '.join(flags)}", flush=True)
    result = subprocess.run(
        ["make", "-C", str(root / path), "-Bn", "-j1", "--print-directory", *flags],
        cwd=root, env=env, input=source, text=True, stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT, check=True, timeout=120,
    )
    entries = parse_commands(result.stdout, root / path)
    if not entries:
        raise ValueError(f"No compiler commands found in {path}; previous database preserved")
    return entries


def generate(root: Path, env: dict, host_only=False) -> Path:
    """Keep existing NEMU configuration and write atomically only after all targets succeed."""
    if not (root / "nemu/include/generated/autoconf.h").is_file():
        raise ValueError("NEMU generated config missing; run ./lab configure pa1 (first setup) or make -C nemu menuconfig")
    arch = selected(root)
    if arch.clang_target is None and not host_only:
        raise ValueError("LLVM does not model the upstream loongarch32r ABI; use ./lab clangd --host-only for NEMU/native, and the course cross-GCC for guest code")
    commands = {}
    # Directory messages must be ordered and English even under a Chinese locale
    # or when invoked via a parallel parent make. Do not inherit its jobserver.
    env = {**env, "LC_ALL": "C", "MAKEFLAGS": "", "MFLAGS": ""}
    for path, *flags in targets(arch, host_only):
        if not available(root, path):
            print(f"clangd: skipping {path} (source or staged dependency not installed)")
            continue
        for entry in read_target(root, env, path, *flags):
            commands[entry["file"]] = entry
    if not host_only:
        add_guest_headers(root, env, arch, commands)
    # The public host harnesses
    template = commands[str(root / "nemu/src/monitor/sdb/expr.c")]
    for filename in ("expr-driver.c", "dispatch-driver.c"):
        driver = root / "tests" / filename
        commands[str(driver)] = rebind(template, driver,
                                      "-I" + str(root / "nemu/src/monitor/sdb"))
    native = commands[str(root / "tests/am-smoke/main.c")]
    driver = root / "tests/klib-driver.c"
    commands[str(driver)] = rebind(native, driver, "-D__NATIVE_USE_KLIB__")
    commands = {path: {**entry, "arguments": list(entry["arguments"])}
                for path, entry in commands.items()}
    if not host_only:
        for entry in commands.values():
            args = entry["arguments"]
            if any(arg.startswith("-DARCH_H=") or arg == "-D__NAVY__" for arg in args) and "-D__ISA_NATIVE__" not in args:
                # The database is for Clang's frontend. Keep all Make flags, but
                # avoid querying GCC with Clang-only --target (notably x86 Navy
                # uses the host GCC name even though it compiles 32-bit guests).
                cxx = "++" in Path(args[0]).name
                args[0] = shutil.which("clang++" if cxx else "clang") or ("clang++" if cxx else "clang")
                args.insert(1, "--target=" + arch.clang_target)
    if (root / "fceux-am").is_dir() and not (root / "fceux-am/nes/gen/roms.h").is_file():
        print('clangd: FCEUX resource header missing; run eval "$(./lab env)" then '
              'make -C fceux-am ARCH=native rom (no ROM download required)')
    return write_database(root, commands)


def add_guest_headers(root, env, arch, commands):
    # The upstream CPU-test runner executes tests and removes generated Makefiles.
    # Instead give make an in-memory manifest: compile each source with the same
    # AM rules, but NEVER execute or link this many-main dry-run-only target.
    source = "NAME = clangd-cpu-tests\nSRCS = $(sort $(wildcard tests/*.c))\ninclude $(AM_HOME)/Makefile\n"
    if (root / "am-kernels").is_dir():
        entries = read_target(root, env, "am-kernels/tests/cpu-tests", "-f", "-",
                              "ARCH=" + arch.am, "image", source=source)
    else:
        # PA0 still needs real guest AM/klib flags; host tooling supplies a tiny
        # AM consumer without introducing the PA1 client project early.
        entries = read_target(root, env, "tests/am-smoke", "ARCH=" + arch.am, "image")
    for entry in entries:
        if entry["file"] != str(root / "tests/am-smoke/main.c"):
            commands[entry["file"]] = entry
    required = ("abstract-machine/klib/src/string.c", "nemu/src/monitor/sdb/expr.c",
                "tests/am-smoke/main.c")
    missing = [path for path in required if str(root / path) not in commands]
    if missing:
        raise ValueError("Required course compile commands missing: " + ", ".join(missing)
                         + "; check the selected ISA and Makefiles. Previous database preserved.")
    # Standalone AM headers must not accidentally borrow native Context definitions
    # just because a native source happens to be the closest filename in the CDB.
    template = commands[str(root / "abstract-machine/klib/src/string.c")]
    headers = [*(root / "abstract-machine/am/include").glob("*.h"),
               *(root / "abstract-machine/klib/include").glob("*.h"),
               root / "abstract-machine/am/include" / arch.am_header]
    for header in headers:
        commands[str(header)] = rebind(template, header)


def write_database(root, commands):
    database = root / "compile_commands.json"
    # NamedTemporaryFile + replace keeps clangd from reading a partially written JSON.
    tmp = None
    try:
        with tempfile.NamedTemporaryFile(mode="w", encoding="utf-8", dir=root,
                                         prefix=".compile_commands-", suffix=".json", delete=False) as out:
            tmp = Path(out.name)
            json.dump([commands[key] for key in sorted(commands)], out, indent=2)
            out.write("\n")
        tmp.replace(database)
    finally:
        if tmp is not None:
            tmp.unlink(missing_ok=True)
    print(f"clangd: wrote {len(commands)} entries to {database}")
    return database


def check(root: Path, host_only=False) -> int:
    """Use the actual language server, not a JSON syntax check. Keep full logs locally."""
    executable = shutil.which("clangd")
    if not executable:
        raise ValueError("clangd missing: install package clang")
    logs = root / "tests/build/clangd"
    logs.mkdir(parents=True, exist_ok=True)
    drivers = ",".join(filter(None, (shutil.which("gcc"), shutil.which("g++"))))
    failures = 0
    files = [path for path in check_files(selected(root), host_only) if available(root, path)]
    for path in files:
        result = subprocess.run(
            [executable, f"--check={root / path}", f"--query-driver={drivers}", "--enable-config",
             # Check diagnostics, not experimental refactoring rewrites. clangd 23
             # has overlapping-replacement self-test failures on NEMU macros.
             "--tweaks=none"],
            cwd=root, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=90,
        )
        log = logs / (path.replace("/", "__") + ".log")
        log.write_text(result.stdout)
        print(f"{'FAIL' if result.returncode else 'PASS'} {path}")
        if result.returncode:
            failures += 1
            for line in result.stdout.splitlines():
                if line.startswith("E["):
                    print("  " + line.split("] ", 1)[-1])
            print(f"  See {log}")
    print(f"clangd: {len(files) - failures}/{len(files)} files have no errors; diagnostics were not suppressed")
    return int(failures > 0)
