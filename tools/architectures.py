"""Architecture metadata shared by the workflow and clangd; NEMU .config is truth."""
from __future__ import annotations

from dataclasses import dataclass
from pathlib import Path
import re


@dataclass(frozen=True)
class Architecture:
    isa: str
    config_symbol: str
    am_header: str
    clang_target: str | None
    cross_prefix: str
    probe_flags: tuple[str, ...]
    capstone_arch: str
    capstone_mode: str

    @property
    def am(self):
        return self.isa + "-nemu"

    @property
    def am_source(self):
        return {"riscv32": "riscv", "riscv64": "riscv",
                "loongarch32r": "loongarch", "mips32": "mips"}.get(self.isa, self.isa)


ARCHITECTURES = {
    a.isa: a for a in (
        Architecture("x86", "ISA_x86", "arch/x86-nemu.h", "i386-unknown-none-elf",
                     "", ("-m32", "-ffreestanding"), "CS_ARCH_X86", "CS_MODE_32"),
        Architecture("mips32", "ISA_mips32", "arch/mips32-nemu.h", "mipsel-unknown-none-elf",
                     "mips-linux-gnu-", ("-march=mips32", "-EL", "-ffreestanding"), "CS_ARCH_MIPS", "CS_MODE_MIPS32"),
        Architecture("riscv32", "ISA_riscv", "arch/riscv.h", "riscv32-unknown-elf",
                     "riscv64-linux-gnu-", ("-march=rv32im_zicsr", "-mabi=ilp32", "-ffreestanding"), "CS_ARCH_RISCV", "CS_MODE_RISCV32"),
        Architecture("riscv64", "ISA_riscv", "arch/riscv.h", "riscv64-unknown-elf",
                     "riscv64-linux-gnu-", ("-march=rv64g", "-mabi=lp64d", "-ffreestanding"), "CS_ARCH_RISCV", "CS_MODE_RISCV64"),
        # Upstream's reduced LoongArch32 ABI is not LLVM's LoongArch64 ABI.
        # Never claim that --target=loongarch64 models this course architecture.
        Architecture("loongarch32r", "ISA_loongarch32r", "arch/loongarch32r-nemu.h", None,
                     "loongarch32r-linux-gnusf-", ("-ffreestanding",), "CS_ARCH_LOONGARCH", "CS_MODE_LOONGARCH32"),
    )
}
DEFAULT_ISA = "riscv32"


def config_values(root: Path) -> dict[str, str]:
    path = root / "nemu/.config"
    if not path.exists():
        return {}
    result = {}
    for line in path.read_text().splitlines():
        match = re.fullmatch(r'CONFIG_(\w+)=(.*)', line)
        if match:
            result[match[1]] = match[2].strip('"')
    return result


def selected(root: Path) -> Architecture:
    values = config_values(root)
    isa = values.get("ISA", DEFAULT_ISA)
    if isa not in ARCHITECTURES:
        raise ValueError(f"Unsupported NEMU ISA {isa!r}; supported: {', '.join(ARCHITECTURES)}")
    return ARCHITECTURES[isa]


def binary(root: Path) -> Path:
    values = config_values(root)
    if values and values.get("TARGET_NATIVE_ELF") != "y":
        raise ValueError("run/check requires NEMU's Executable on Linux Native target; use direct make for shared/AM targets")
    return root / "nemu/build" / f"{selected(root).isa}-nemu-{values.get('ENGINE', 'interpreter')}"


def preset(profile: str, isa: str) -> str:
    arch = ARCHITECTURES[isa]
    lines = [f"CONFIG_{arch.config_symbol}=y"]
    if arch.config_symbol == "ISA_riscv":
        lines.append("CONFIG_RV64=y" if isa == "riscv64" else "# CONFIG_RV64 is not set")
    lines += ["CONFIG_TARGET_NATIVE_ELF=y", "CONFIG_CC_DEBUG=y", "CONFIG_ITRACE=y", "# CONFIG_DIFFTEST is not set"]
    if profile == "pa1":
        lines.append("# CONFIG_DEVICE is not set")
    else:
        lines += ["CONFIG_DEVICE=y", "# CONFIG_HAS_AUDIO is not set", "# CONFIG_HAS_DISK is not set"]
        lines.append("CONFIG_VGA_SHOW_SCREEN=y" if profile == "pa2" else "# CONFIG_VGA_SHOW_SCREEN is not set")
    return "\n".join(lines) + "\n"
