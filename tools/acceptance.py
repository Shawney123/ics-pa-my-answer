"""Public, independently selectable checks against student code; no solutions.

The runner never fetches projects or changes .config. PASS means only that the
selected public assertions passed. Interactive/integration criteria stay MANUAL.
"""
from __future__ import annotations

from dataclasses import dataclass
import json
from pathlib import Path
import re
import shlex
import shutil
import subprocess
import time


@dataclass(frozen=True)
class Case:
    name: str
    title: str
    kind: str
    requires: str = ""
    instruction: str = ""
    optional: bool = False


def cases(lab, stage):
    def group(kind, items, requires=""):
        return [Case(name, title, kind, requires, optional=name in {"snprintf", "short-circuit"}) for name, title in items]

    registry = {
        "pa0": group("infra", [("nemu", "内置镜像批处理"), ("native", "native TRM 启动退出"), ("am", "客户机 AM 镜像构建")]),
        "pa1.debugger": group("debugger", [("si", "缺省单步与指定步数"), ("si-args", "单步非法参数与溢出"), ("info-r", "寄存器显示命令分派"), ("x", "读取两个已知内存字"), ("x-args", "内存扫描非法参数")]) + group("monitor", [("q", "直接退出返回状态"), ("registers", "实际寄存器显示")]),
        "pa1.expr": group("expr", [("lexer", "数字、空格、加号分词（不调用求值）"), ("number", "整数常量"), ("add-sub", "加减及左结合"), ("mul-div", "乘除及左结合"), ("precedence", "运算符优先级"), ("parentheses", "括号与嵌套"), ("overflow", "按 word_t 宽度回绕"), ("random", "固定种子随机算术差分"), ("invalid", "无效表达式"), ("divide-zero", "除零报告失败")]) + group("monitor", [("p", "p 命令接入表达式求值")], "算术表达式已实现"),
        "pa1.watchpoints": group("expr", [("hex", "十六进制常量"), ("unary", "负号与二元运算符区分"), ("register", "寄存器表达式"), ("dereference", "解引用已知内存"), ("logic", "比较与逻辑运算"), ("short-circuit", "逻辑与短路")]) + group("watch", [("lifecycle", "建立、列出、删除一个监视点"), ("pool", "池耗尽与删除后复用"), ("trigger", "PC 改变后停止执行")], "表达式求值、w/d/info w；trigger 还需要 si"),
        "pa2.klib": group("klib", [(name, title) for name, title in [
            ("strlen", "字符串长度"), ("strcpy", "复制与终止符"), ("strncpy", "限长复制与补零"), ("strcat", "追加字符串"), ("strcmp", "字符串比较"), ("strncmp", "限长比较"), ("memset", "字节填充"), ("memcpy", "内存复制"), ("memmove", "双向重叠复制"), ("memcmp", "内存比较与无符号字节"), ("sprintf", "基本格式化"), ("printf", "putch 输出与返回长度"), ("snprintf", "限长格式化（选做，显式选择）")]]),
        "pa2.ioe": group("guest", [("timer", "时钟递增且不倒退"), ("gpu-config", "GPU 报告尺寸与存在状态")], "CPU、TRM；menuconfig 中启用相应设备"),
        "pa3.cte": group("guest", [("yield", "连续三次自陷并返回"), ("kcontext", "新上下文入口与参数")], "CPU、TRM、异常指令及 CTE；AM 断言可能依赖 printf"),
        "pa3.loader": group("nanos-loader", [("segments", "两个 ELF LOAD 段按偏移装载"), ("bss", "BSS 清零且不越过段边界"), ("entry", "返回 ELF 入口")], "64 位宿主；仅测试未启用 HAS_VME 的 loader，不依赖学生 fs/syscall"),
        "pa3.fs": group("nanos-fs", [("read", "读取普通文件并推进偏移"), ("eof", "截断到文件末尾与 EOF"), ("seek", "三种 seek 基准"), ("offsets", "不同文件偏移与重新打开"), ("write", "文件写入再读取")], "按用例只需 open/read 或相应 seek/write/close；使用测试 ramdisk，不依赖学生 loader/设备"),
        "pa4.context": group("guest", [("switch", "两个 AM 上下文交替 yield 并保留局部状态")], "kcontext、yield、Context 保存恢复；此项不检查 Nanos 调度器"),
    }
    manual = {
        "pa2.trace": [("itrace", "踪迹", "启用 itrace，逐条核对内置程序的 PC、指令字和反汇编。"), ("difftest", "差分测试", "准备独立 REF 后按讲义启用 DiffTest；正常程序一致，故意制造错配必须报告失败。")],
        "pa2.ioe": [("keyboard", "键盘", "运行 am-tests 键盘用例，实际按下/释放不同键并检查键码和状态。"), ("gpu", "帧缓冲与同步", "运行 am-tests 图形用例，实际检查像素、边界和同步后的画面。")],
        "pa3.loader": [("elf", "ELF 段装载", "先只实现 loader：用 dummy 的 readelf -l 对照 LOAD 段；检查文件内容、BSS 清零和入口地址。"), ("dummy", "dummy 与退出系统调用", "按 3.3 节装入 /bin/dummy，观察执行到 SYS_exit；不能将装载日志或监视器退出当成通过。"), ("hello", "write 系统调用", "再装入 /bin/hello，逐项核对 stdout 内容、write 返回长度和退出。")],
        "pa3.fs": [("guest-files", "客户机普通文件集成", "在实际客户机中用已知内容文件检查 open/read、文件长度和 EOF；重复读取按实际返回长度推进。"), ("devices", "设备文件", "先检查 /proc/dispinfo，再检查 /dev/events 和 /dev/fb；对照 NDL 的实际访问。")],
        "pa3.apps": [("ndl", "NDL 时钟与画布", "独立运行 Navy timer 和图形测试，核对时间单位和画布裁剪。"), ("sdl", "miniSDL 事件与绘图", "分开运行事件和绘图程序，核对键盘状态、像素格式和更新区域。"), ("nterm", "终端", "运行 NTerm，实际输入命令并检查输出与程序退出。")],
        "pa4.context": [("scheduler", "Nanos 协作调度", "启用讲义对应配置，先创建两个内核线程，验证 yield 后两个线程各自递增且局部状态保留。")],
        "pa4.vme": [("map", "页表映射", "先检查单个虚拟地址的页表项、权限与翻译结果，再运行用户程序。"), ("isolation", "地址空间隔离", "两个进程在相同虚拟地址保存不同数据，切换多次后各自读取自己的值。"), ("brk", "堆增长", "用用户程序逐页增长堆并写入数据，检查旧页内容、边界和跨页访问。")],
        "pa4.preempt": [("timer-irq", "时钟中断", "在用户程序不主动 yield 时观察周期时钟中断及返回地址。"), ("preemption", "抢占调度", "两个不主动 yield 的程序均持续推进；结合中断记录核对切换。"), ("stacks", "内核用户栈", "检查系统调用与时钟中断交错时的内核/用户栈和寄存器恢复。")],
        "pa4.showcase": [("apps", "完整应用", "按 4.5 节逐个运行已具备合法资源的应用，实际检查输入、显示和退出。"), ("audio", "音频选做", "实际检查播放内容、环形缓冲边界和连续播放；无声后端不能验收音频。"), ("disk", "磁盘选做", "使用临时磁盘镜像验证读写、跨块和边界，不使用个人数据盘。")],
    }
    if stage == "pa2.cpu":
        directory = lab.ROOT / "am-kernels/tests/cpu-tests/tests"
        return [Case(p.stem, "独立客户机程序", "cpu", "CPU/TRM；部分程序还依赖 klib") for p in sorted(directory.glob("*.c"))]
    result = registry.get(stage, [])
    return result + [Case(name, title, "manual", instruction=instruction) for name, title, instruction in manual.get(stage, [])]


class CheckFailure(Exception):
    pass


class Runner:
    def __init__(self, lab, timeout):
        self.lab, self.root, self.timeout = lab, lab.ROOT, timeout
        self.built = False
        self.flags = None
        self.dry_run = None
        self.transcript = []
        self.build_transcript = []
        self.events = []
        self.compiled = {}

    def event(self, key, text):
        self.events.append((key, str(text)))

    def begin(self, input, expected):
        self.event("INPUT", input)
        self.event("EXPECTED", expected)

    def output(self, text):
        if isinstance(text, bytes):
            text = text.decode(errors="replace")
        self.transcript.append(text)
        for key, value in re.findall(r"(?m)^@@PA:(INPUT|EXPECTED|ACTUAL|PASS|FAIL)\t([^\n]*)", text):
            self.event(key, value)

    def command(self, args, *, cwd=None, input=None, build=False):
        destination = self.build_transcript if build else self.transcript
        destination.append("+ " + shlex.join(map(str, args)))
        try:
            result = subprocess.run(list(map(str, args)), cwd=cwd or self.root,
                                    env=self.lab.environment(), input=input, text=True,
                                    stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                    timeout=max(180, self.timeout) if build else self.timeout)
        except subprocess.TimeoutExpired as error:
            text = error.stdout or ""
            if isinstance(text, bytes):
                text = text.decode(errors="replace")
            if build:
                destination.append(text)
                raise RuntimeError("构建超时；查看编译日志") from error
            self.output(text)
            raise CheckFailure(f"执行超时（{self.timeout} 秒）") from error
        if build:
            destination.append(result.stdout)
        else:
            self.output(result.stdout)
        if result.returncode:
            message = (f"进程被信号 {-result.returncode} 终止" if result.returncode < 0
                       else f"进程退出码 {result.returncode}")
            if build:
                raise RuntimeError("构建失败；查看编译/链接日志：" + message)
            if "@@PA:INPUT\t" not in result.stdout:
                self.event("ACTUAL", clean_output(result.stdout) or "（无输出）")
            raise CheckFailure(message)
        return result.stdout

    def results(self, case, status, detail):
        """Only public assertions enter the reading log; diagnostics stay separate."""
        items = []
        for key, value in self.events:
            if key == "INPUT":
                items.append({"input": value, "expected": "", "actual": [], "status": ""})
            elif items:
                if key == "EXPECTED":
                    items[-1]["expected"] = value
                elif key == "ACTUAL":
                    items[-1]["actual"].append(value)
                else:
                    items[-1]["status"] = key
        if status in {"FAIL", "ERROR"}:
            if items and not items[-1]["status"]:
                item = items[-1]
                item["status"] = status
                item["actual"].append(detail)
            elif not any(item["status"] in {"FAIL", "ERROR"} for item in items):
                items.append({"input": case.title, "expected": case.title + "；正常完成",
                              "actual": [detail], "status": status})
        for item in items:
            if not item["status"]:
                item["status"] = "PASS" if status == "PASS" else "SETUP"
        return items

    def reading_log(self, case, status, detail, items):
        lines = [f"{status}  {case.name}: {case.title}"]
        if case.requires:
            lines.append("前提: " + case.requires)
        for index, item in enumerate(items, 1):
            lines.extend(["", f"[{item['status']}] 输入 {index}:"])
            lines.extend("  " + line for line in item["input"].splitlines() or ["（空字符串）"])
            if item["status"] in {"FAIL", "ERROR"}:
                lines.append("  预期: " + (item["expected"] or case.title))
                lines.append("  实际: " + ("；".join(item["actual"]) or detail))
        if detail:
            lines.extend(["", "说明: " + detail])
        return "\n".join(lines) + "\n"

    def need(self, project):
        self.lab.require_project(project)

    def nemu(self):
        if not self.built:
            self.need("nemu")
            from architectures import binary
            binary(self.root)  # Reject a shared/AM target before building anything.
            self.command(["make", "-C", self.root / "nemu"], build=True)
            self.built = True

    def compile_flags(self):
        if self.flags is None:
            self.need("nemu")
            if not (self.root / "nemu/include/generated/autoconf.h").is_file():
                raise ValueError("NEMU 尚未配置；先按讲义 make menuconfig 或 ./lab configure pa1 --isa ISA")
            from clangd import parse_commands
            self.dry_run = self.command(["make", "-C", self.root / "nemu", "-nB", "-j1", "--print-directory"], build=True)
            entries = parse_commands(self.dry_run, self.root)
            template = next(e for e in entries if e["file"].endswith("/src/monitor/sdb/commands.c"))
            original = iter(template["arguments"])
            self.flags = []
            for arg in original:
                if arg in {"-o", "-MF", "-MT", "-MQ"}:
                    next(original)
                elif arg not in {"-c", "-MMD", "-MD"} and not arg.endswith("/commands.c") and arg != "src/monitor/sdb/commands.c":
                    self.flags.append(arg)
        return list(self.flags)

    def host_driver(self, case, family):
        output = self.root / f"tests/build/acceptance/{family}-{case.name}"
        output.parent.mkdir(parents=True, exist_ok=True)
        macro = "-DCASE_" + case.name.replace("-", "_")
        if family == "debugger":
            args = self.compile_flags() + ["-ffunction-sections", "-fdata-sections", "-Wno-unused-function", "-Wno-unused-variable", macro,
                    "-I" + str(self.root / "nemu/src/monitor/sdb"), self.root / "tests/acceptance/debugger.c",
                    self.root / "nemu/src/monitor/sdb/commands.c", "-Wl,--gc-sections", "-o", output]
        else:
            self.need("abstract-machine")
            compiler = shutil.which("gcc")
            if not compiler:
                raise ValueError("gcc is required for native klib checks")
            args = [compiler, "-std=gnu11", "-O0", "-fno-builtin", "-ffunction-sections", "-fdata-sections",
                    "-D__ISA_NATIVE__", "-D__NATIVE_USE_KLIB__", '-DARCH_H="arch/native.h"', macro,
                    "-I" + str(self.root / "abstract-machine/am/include"), "-I" + str(self.root / "abstract-machine/klib/include"),
                    self.root / "tests/acceptance/klib.c", self.root / "abstract-machine/klib/src/string.c",
                    self.root / "abstract-machine/klib/src/stdio.c", "-Wl,--gc-sections", "-o", output]
        self.command(args, cwd=self.root / "nemu" if family == "debugger" else self.root, build=True)
        text = self.command([output])
        self.require("ACCEPTANCE_OK" in text, "driver 未完成全部断言")
        if case.name == "x":
            self.begin("x 2 CONFIG_MBASE；内存前两个字为 0x1234abcd、0x89abcdef", "依次显示 1234abcd 和 89abcdef")
            self.event("ACTUAL", clean_output(text))
            self.require(all(re.search(value, text, re.I) for value in ("1234abcd", "89abcdef")), "x 未显示两个已知内存字")
        if family == "klib" and case.name == "printf":
            self.begin('printf("PUBLIC:%s:%d\\n", "n", -12) → putch 输出', "PUBLIC:n:-12\\n")
            self.event("ACTUAL", clean_output(text))
            self.require("PUBLIC:n:-12\n" in text, "printf 未输出预期内容")

    @staticmethod
    def require(condition, message):
        if not condition:
            if "@@PA:INPUT\t" not in result.stdout:
                self.event("ACTUAL", clean_output(result.stdout) or "（无输出）")
            raise CheckFailure(message)

    def expression(self, case):
        if "expr" not in self.compiled:
            self.nemu()
            flags = self.compile_flags()
            out = self.root / "tests/build/acceptance/expr"
            out.parent.mkdir(parents=True, exist_ok=True)
            driver = out.with_suffix(".o")
            self.command(flags + ["-I" + str(self.root / "nemu/src/monitor/sdb"), "-c", self.root / "tests/acceptance/expr.c", "-o", driver], cwd=self.root / "nemu", build=True)
            # Reuse the student's real link command, including selected libraries,
            # sanitizers and LTO. Replace only main with the assertion driver.
            link = None
            for line in self.dry_run.splitlines():
                try:
                    args = shlex.split(line)
                except ValueError:
                    continue
                if args and "-o" in args and "-c" not in args and any(a.endswith("/nemu-main.o") for a in args):
                    link = args
            if link is None:
                raise ValueError("找不到 NEMU 链接命令；当前引擎的表达式驱动不受支持")
            link = [str(driver) if a.endswith("/nemu-main.o") else a for a in link]
            link[link.index("-o") + 1] = str(out)
            self.command(link, cwd=self.root / "nemu", build=True)
            self.compiled["expr"] = out
        text = self.command([self.compiled["expr"], case.name], cwd=self.root / "nemu")
        self.require("ACCEPTANCE_OK" in text, "表达式驱动未完成")

    def monitor(self, script, expected="按命令完成检查，正常退出"):
        self.begin(script.rstrip("\n"), expected)
        self.nemu()
        text = self.command([self.lab.binary(self.root)], cwd=self.root / "nemu", input=script)
        self.event("ACTUAL", clean_output(text))
        return text

    def check_monitor(self, case):
        if case.name == "q":
            self.monitor("q\n", "正常退出，退出码 0")
        elif case.name == "p":
            text = self.monitor("p 1 + 2 * 3\nq\n", "p 单独打印 7 或 0x7；退出码 0")
            self.require("LAB_TODO" not in text and re.search(r"(?m)^\s*(?:7|0x0*7)\s*$", text), "p 应单独打印计算结果 7（十进制或十六进制）")
        else:
            text = self.monitor("info r\nq\n", "显示所选架构的实际寄存器名和数值；退出码 0")
            arch = self.lab.selected(self.root).isa
            register = {"riscv32": "ra", "riscv64": "ra", "x86": "eax", "mips32": "at", "loongarch32r": "ra"}[arch]
            self.require(re.search(r"\b" + register + r"\b", text) and re.search(r"0x[0-9a-f]+|\b\d{2,}\b", text, re.I), "未找到实际寄存器名和数值")

    def watch(self, case):
        marker = "q - Exit NEMU"
        delimiter = "help q\n"
        if case.name == "lifecycle":
            script = "w 123456789\n" + delimiter + "info w\n" + delimiter + "d 0\n" + delimiter + "info w\n" + delimiter + "q\n"
            sections = self.monitor(script, "监视点建立后可见、删除后消失；池耗尽可拒绝，释放后可复用").split(marker)
            self.require(len(sections) == 5, "无法划分监视点输出")
            self.require("123456789" in sections[1] and "123456789" not in sections[3], "info w 应显示建立的表达式，删除后消失（初始编号 0）")
        elif case.name == "pool":
            values = [str(123450000 + i) for i in range(33)]
            script = "".join("w " + value + "\n" for value in values) + delimiter + "info w\n" + delimiter + "d 0\nw 234567891\n" + delimiter + "info w\n" + delimiter + "q\n"
            sections = self.monitor(script, "监视点建立后可见、删除后消失；池耗尽可拒绝，释放后可复用").split(marker)
            self.require(len(sections) == 5, "无法划分监视点池输出")
            self.require(all(v in sections[1] for v in values[:32]) and values[32] not in sections[1], "32 个监视点后应拒绝第 33 个，且不崩溃")
            self.require("234567891" in sections[3] and values[0] not in sections[3], "删除后应能复用槽位")
        else:
            text = self.monitor("w $pc\nc\nq\n", "c 在程序结束前停止，报告监视点及 old/new 值")
            self.require("HIT GOOD TRAP" not in text and "HIT BAD TRAP" not in text, "PC 监视点应在程序结束前停止 c")
            self.require(re.search(r"watchpoint|监视点", text, re.I) and re.search(r"old|旧", text, re.I) and re.search(r"new|新", text, re.I), "应报告监视点及变化前后的值")

    def guest(self, case):
        self.need("abstract-machine")
        if case.name in {"timer", "gpu-config"}:
            config = self.lab.config_values(self.root)
            device = "HAS_TIMER" if case.name == "timer" else "HAS_VGA"
            if config.get("DEVICE") != "y" or config.get(device) != "y":
                raise ValueError(f"当前 .config 未启用 DEVICE/{device}；按讲义用 make -C nemu menuconfig 启用，本测试不会重配")
        self.nemu()
        work = self.root / f"tests/build/acceptance/guest-{case.name}"
        work.mkdir(parents=True, exist_ok=True)
        source = self.root / "tests/acceptance/am.c"
        # Copy the supplied probe, never modify the student's AM or configuration.
        (work / "main.c").write_bytes(source.read_bytes())
        shutil.copy2(self.root / "tests/acceptance/report.h", work / "report.h")
        (work / "Makefile").write_text("NAME = acceptance\nSRCS = main.c\nCFLAGS += -DCASE_" + case.name.replace("-", "_") + "\ninclude $(AM_HOME)/Makefile\n")
        arch = self.lab.selected(self.root).am
        self.command(["make", "-C", work, "ARCH=" + arch, "image"], build=True)
        image = work / f"build/acceptance-{arch}.bin"
        self.begin(f"AM 探针 {case.name}，ARCH={arch}", "探针各项断言通过，halt(0)，HIT GOOD TRAP")
        text = self.command([self.lab.binary(self.root), "--batch", image], cwd=self.root / "nemu")
        self.require("ACCEPTANCE_OK" in text and "HIT GOOD TRAP" in text and "ACCEPTANCE_FAILED" not in text, "客户机必须完成断言并 HIT GOOD TRAP")

    def infra(self, case):
        self.begin({"nemu": "NEMU --batch（内置镜像）", "native": "AM smoke, ARCH=native", "am": "AM smoke, ARCH=" + self.lab.selected(self.root).am}[case.name],
                   "构建成功" if case.name == "am" else "退出码 0；" + ("HIT GOOD TRAP" if case.name == "nemu" else "AM_SMOKE_OK"))
        if case.name == "nemu":
            self.nemu()
            text = self.command([self.lab.binary(self.root), "--batch"], cwd=self.root / "nemu")
            self.require("HIT GOOD TRAP" in text, "缺少 GOOD TRAP")
        else:
            self.need("abstract-machine")
            arch = "native" if case.name == "native" else self.lab.selected(self.root).am
            self.command(["make", "-C", self.root / "tests/am-smoke", "ARCH=" + arch, "image"], build=True)
            if case.name == "native":
                text = self.command([self.root / "tests/am-smoke/build/am-smoke-native.elf"])
                self.require("AM_SMOKE_OK" in text, "缺少启动标记")

    def nanos(self, case):
        self.need("nanos-lite")
        self.need("abstract-machine")
        import platform
        if case.kind == "nanos-loader" and platform.machine() not in {"x86_64", "AMD64"}:
            raise ValueError("ELF 装载宿主探针目前只支持 x86_64")
        work = self.root / f"tests/build/acceptance/{case.kind}-{case.name}"
        work.mkdir(parents=True, exist_ok=True)
        component = "loader" if case.kind == "nanos-loader" else "fs"
        # The unchanged implementation is copied so its relative files.h include
        # can use our small public fixture instead of generated Navy resources.
        (work / f"student-{component}.c").write_bytes((self.root / f"nanos-lite/src/{component}.c").read_bytes())
        (work / "files.h").write_text('{"/fixture-a",8,0,NULL,NULL},\n{"/fixture-b",4,8,NULL,NULL},\n')
        compiler = shutil.which("gcc")
        if not compiler:
            raise ValueError("gcc is required for Nanos host probes")
        out = work / "driver"
        self.command([compiler, "-std=gnu11", "-O0", "-fno-builtin", "-ffunction-sections", "-fdata-sections",
                      "-D__ISA_NATIVE__", "-D__ISA_AM_NATIVE__", '-DARCH_H="arch/native.h"', "-DCASE_"+case.name.replace("-","_"),
                      "-I"+str(work), "-I"+str(self.root / "nanos-lite/include"), "-I"+str(self.root / "abstract-machine/am/include"),
                      "-I"+str(self.root / "abstract-machine/klib/include"), self.root / f"tests/acceptance/{case.kind}.c",
                      "-Wl,--gc-sections", "-o", out], build=True)
        text = self.command([out])
        self.require("ACCEPTANCE_OK" in text, "Nanos 驱动未完成全部断言")

    def cpu(self, case):
        self.need("am-kernels")
        directory = self.root / "am-kernels/tests/cpu-tests"
        source = directory / f"tests/{case.name}.c"
        self.begin(str(source.relative_to(self.root)) + "\n" + source.read_text(),
                   "所有 check() 通过，退出码 0 且 HIT GOOD TRAP")
        self.nemu()
        harness = directory / "build/lab-harness.mk"
        harness.parent.mkdir(parents=True, exist_ok=True)
        harness.write_text(f"NAME = {case.name}\nSRCS = tests/{source.name}\ninclude $(AM_HOME)/Makefile\n")
        arch = self.lab.selected(self.root).am
        self.command(["make", "--no-print-directory", "-s", "-C", directory,
                      "-f", harness, "ARCH=" + arch, "image"], build=True)
        text = self.command([self.lab.binary(self.root), "--batch", directory / f"build/{case.name}-{arch}.bin"], cwd=self.root / "nemu")
        self.event("ACTUAL", clean_output(text))
        self.require("HIT GOOD TRAP" in text, "未出现 HIT GOOD TRAP")

    def execute(self, case):
        if case.kind == "cpu":
            self.cpu(case)
        elif case.kind in {"debugger", "klib"}:
            self.host_driver(case, case.kind)
        elif case.kind == "expr":
            self.expression(case)
        elif case.kind == "monitor":
            self.check_monitor(case)
        elif case.kind == "watch":
            self.watch(case)
        elif case.kind == "guest":
            self.guest(case)
        elif case.kind == "infra":
            self.infra(case)
        elif case.kind in {"nanos-loader", "nanos-fs"}:
            self.nanos(case)
        else:
            raise ValueError("Unknown automated check kind: " + case.kind)


def clean_output(text):
    """Keep behavior evidence without banners, ANSI colors or report packets."""
    text = re.sub(r"\x1b\[[0-?]*[ -/]*[@-~]", "", text)
    if "(nemu)" in text:
        text = text[text.index("(nemu)"):]
    lines = [line.strip() for line in text.splitlines() if line.strip() and not line.startswith("@@PA:")]
    lines = [line for line in lines if line != "ACCEPTANCE_OK" and not re.match(
        r"\[src/(?:utils/log|memory/paddr|monitor/monitor)\.c:|Welcome to |For help,|Public seed:", line)]
    return "\n".join(lines[-24:]) or "（无相关输出）"


def check(lab, stage=None, selected_cases=None, *, listing=False, timeout=15, report=None):
    if timeout <= 0:
        raise ValueError("--timeout must be positive")
    stages = [lab.stage_by_id(stage)] if stage else lab.load_stages()
    if stage is None and not listing:
        raise ValueError("指定阶段，或使用 ./lab check --list 查看测试目录")
    if selected_cases and not stage:
        raise ValueError("--case 需要指定阶段")
    requested = list(dict.fromkeys(selected_cases or []))
    catalog = [(s, cases(lab, s["id"])) for s in stages]
    if stage == "pa2.cpu" and not catalog[0][1]:
        if not listing:
            lab.require_project("am-kernels")
            raise ValueError("cpu-tests 目录为空；空集合不能通过")
    if requested:
        known = {c.name for _, items in catalog for c in items}
        unknown = set(requested) - known
        if unknown:
            raise ValueError("未知用例: " + ", ".join(sorted(unknown)) + "; 用 --list 查看")
    if listing:
        for info, items in catalog:
            print(info["id"] + "  " + info["title"])
            if not items:
                print("  [NOT INSTALLED] 按讲义获取 am-kernels 后可列出 cpu-tests")
            for case in items:
                if requested and case.name not in requested:
                    continue
                mode = "MANUAL" if case.kind == "manual" else "AUTO"
                if case.optional:
                    mode += "/OPTIONAL"
                print(f"  {case.name:18} [{mode}] {case.title}" + (f"；前提: {case.requires}" if case.requires else ""))
        return 0
    runner = Runner(lab, timeout)
    records = []
    for info, items in catalog:
        for case in items:
            if requested and case.name not in requested:
                continue
            if case.optional and not requested:
                continue
            start = time.monotonic()
            runner.transcript = []
            runner.build_transcript = []
            runner.events = []
            detail = ""
            if case.kind == "manual":
                status, detail = "MANUAL", "NOT VERIFIED: " + case.instruction
            else:
                try:
                    runner.execute(case)
                    status = "PASS"
                except (CheckFailure, subprocess.TimeoutExpired) as error:
                    status, detail = "FAIL", str(error)
                    if isinstance(error, subprocess.TimeoutExpired) and error.stdout:
                        runner.output(error.stdout.decode(errors="replace") if isinstance(error.stdout, bytes) else error.stdout)
                except (OSError, ValueError, RuntimeError, StopIteration, subprocess.CalledProcessError) as error:
                    status, detail = "ERROR", str(error) or "无法识别当前构建命令"
                    if getattr(error, "stdout", None):
                        runner.output(error.stdout)
            log = lab.ROOT / f"tests/build/acceptance/{info['id']}/{case.name}.log"
            log.parent.mkdir(parents=True, exist_ok=True)
            assertions = runner.results(case, status, detail)
            log.write_text(runner.reading_log(case, status, detail, assertions))
            build_log, raw_log = log.with_suffix(".build.log"), log.with_suffix(".raw.log")
            build_log.write_text("\n".join(runner.build_transcript))
            raw_log.write_text("\n".join(runner.transcript))
            record = {"stage": info["id"], "case": case.name, "status": status, "detail": detail,
                      "log": str(log.relative_to(lab.ROOT)), "build_log": str(build_log.relative_to(lab.ROOT)),
                      "raw_log": str(raw_log.relative_to(lab.ROOT)), "inputs": assertions, "seconds": round(time.monotonic()-start, 3)}
            records.append(record)
            print(f"{status:6} {case.name}: {case.title}", flush=True)
            if detail:
                print("       " + detail)
            for item in assertions:
                label = "输入" if item["status"] != "SETUP" else "夹具"
                print("       " + label + ": " + (item["input"] or "（空字符串）").replace("\n", " → "))
                if item["status"] in {"FAIL", "ERROR"}:
                    print("       预期: " + (item["expected"] or case.title))
                    print("       实际: " + "；".join(item["actual"]).replace("\n", " | "))
            if status in {"FAIL", "ERROR"}:
                print("       日志: " + str(log))
                print("       " + ("编译诊断: " + str(build_log) if status == "ERROR" else "原始输出: " + str(raw_log)))
    if not records:
        raise ValueError("没有运行任何用例；空集合不能通过")
    counts = {status: sum(r["status"] == status for r in records) for status in ("PASS", "FAIL", "ERROR", "MANUAL")}
    print(" / ".join(f"{key} {value}" for key, value in counts.items()))
    if report:
        destination = Path(report)
        destination.parent.mkdir(parents=True, exist_ok=True)
        destination.write_text(json.dumps({"schema": 1, "results": records, "counts": counts}, ensure_ascii=False, indent=2) + "\n")
    if counts["FAIL"]:
        return 1
    return 2 if counts["ERROR"] or counts["MANUAL"] else 0
