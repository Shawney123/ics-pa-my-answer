# 按讲义推进：PA0–PA4

每完成一个小功能即可用 `./lab check STAGE --list` 选择独立用例；详细命令见 [边做边测](testing.md)。

> 分阶段源码：PA0 只保留 nemu、abstract-machine、fceux-am；1.1 执行 `bash init.sh am-kernels`；3.3 依次执行 `bash init.sh nanos-lite`、`bash init.sh navy-apps`。每次获取后刷新 `./lab clangd`。后文指向尚未获取项目的链接，在对应阶段下载后才存在。完整配套讲义：https://shawney123.github.io/ics-pa-gitbook/ics2026/ 。


这不是替代讲义的答案教程，而是“讲义章节 → 当前代码入口 → 如何验证”的索引。
先阅读对应讲义，再做实现；思考题与实验报告仍然由你独立完成。

## 三种检查，三个不同含义

| 命令 | 测什么 | 初始状态 |
|---|---|---|
| `./lab doctor` | 宿主依赖 | 应通过 |
| `./lab smoke` / `./lab test` | 已提供基础设施和工程工具 | 应通过 |
| `./lab check STAGE` | 你实现的实验，或显示手工验收标准 | 未实现者失败；未自动化者返回 2 |

建议按顺序推进；不要在 `cpu-tests` 或 klib 尚不正确时直接跑游戏来猜问题。
以下路径相对于工程根目录；讲义链接指向旁边保留的本地 HTML。

## pa0 · 环境与框架启动

讲义：[0.1](../../ics-pa-gitbook/ics2026/0.1.html)、[0.2](../../ics-pa-gitbook/ics2026/0.2.html)、[0.3](../../ics-pa-gitbook/ics2026/0.3.html)、[0.4](../../ics-pa-gitbook/ics2026/0.4.html)、[0.5](../../ics-pa-gitbook/ics2026/0.5.html)、[0.6](../../ics-pa-gitbook/ics2026/0.6.html)。

运行 `./lab doctor && ./lab smoke && ./lab test`。PA0 的初次启动断言已作为环境准备移除；你仍应按 1.3 阅读 monitor 初始化和启动链。

入口：

- [`tools/lab.py`](../tools/lab.py)
- [`init.sh`](../init.sh)
- [`Makefile`](../Makefile)

验收目标：

- doctor 通过；NEMU 内置程序 GOOD TRAP；native AM 启动退出；不代表 ISA 已完成

## pa1.debugger · 单步、寄存器、内存扫描

讲义：[1.1](../../ics-pa-gitbook/ics2026/1.1.html)、[1.2](../../ics-pa-gitbook/ics2026/1.2.html)、[1.3](../../ics-pa-gitbook/ics2026/1.3.html)、[1.4](../../ics-pa-gitbook/ics2026/1.4.html)。

命令已登记在 `command.c`，去 `commands.c` 写实现。`help si` 是接口说明，不是实现完成的证据。依次测试合法参数、缺省参数、负数、溢出和多余参数。

入口：

- [`nemu/src/monitor/sdb/commands.c`](../nemu/src/monitor/sdb/commands.c)
- [`nemu/src/isa/riscv32/reg.c`](../nemu/src/isa/riscv32/reg.c)

验收目标：

- si 默认一步且拒绝非法参数；info r 展示寄存器；x N EXPR 正确读取内存；q/EOF 正常退出

## pa1.expr · 词法分析与算术表达式

讲义：[1.5](../../ics-pa-gitbook/ics2026/1.5.html)。

先实现 `token.h/lexer.c`，再写 `expr.c`，最后接上 `p`。运行 `./lab check pa1.expr`；测试驱动直接调用你编译出来的 `expr`，不依赖 `p` 是否写完。随机表达式生成器仍需你按讲义实现。

入口：

- [`nemu/src/monitor/sdb/lexer.c`](../nemu/src/monitor/sdb/lexer.c)
- [`nemu/src/monitor/sdb/token.h`](../nemu/src/monitor/sdb/token.h)
- [`nemu/src/monitor/sdb/expr.c`](../nemu/src/monitor/sdb/expr.c)
- [`nemu/tools/gen-expr/gen-expr.c`](../nemu/tools/gen-expr/gen-expr.c)

验收目标：

- ./lab check pa1.expr 通过公开样例（非充分条件）
- 自行加入随机差分测试、括号匹配、优先级与无效表达式测试

## pa1.watchpoints · 寄存器表达式与监视点

讲义：[1.6](../../ics-pa-gitbook/ics2026/1.6.html)、[1.7](../../ics-pa-gitbook/ics2026/1.7.html)。

在原有求值器上扩展，不复制第二份求值代码。监视点池、命令和 CPU 执行后检查分别留在各自模块；本阶段没有用一个永远返回 false 的假检查器充数。

入口：

- [`nemu/src/monitor/sdb/watchpoint.c`](../nemu/src/monitor/sdb/watchpoint.c)
- [`nemu/src/monitor/sdb/commands.c`](../nemu/src/monitor/sdb/commands.c)
- [`nemu/src/monitor/sdb/expr.c`](../nemu/src/monitor/sdb/expr.c)
- [`nemu/src/isa/riscv32/reg.c`](../nemu/src/isa/riscv32/reg.c)
- [`nemu/src/cpu/cpu-exec.c`](../nemu/src/cpu/cpu-exec.c)

验收目标：

- 支持十六进制/寄存器/解引用/关系和逻辑表达式
- 监视点池可分配回收、耗尽不崩溃；表达式值改变后停止执行；删除后不再触发

## pa2.cpu · 指令周期与 RV32IM

讲义：[2.1](../../ics-pa-gitbook/ics2026/2.1.html)、[2.2](../../ics-pa-gitbook/ics2026/2.2.html)。

先跑 `./lab check pa2.cpu --case dummy`，再逐步增加测试，最后 `./lab check pa2.cpu`。每个客户程序独立批处理运行，必须正常退出并输出 GOOD TRAP。结果日志在 `tests/build/acceptance/pa2.cpu/<用例>.log`，记录测试源码；编译与原始运行输出分别保存为 `.build.log` 和 `.raw.log`。

入口：

- [`nemu/src/isa/riscv32/inst.c`](../nemu/src/isa/riscv32/inst.c)
- [`nemu/src/isa/riscv32/local-include/reg.h`](../nemu/src/isa/riscv32/local-include/reg.h)

验收目标：

- ./lab check pa2.cpu；先从单个 cpu-test 开始
- 零寄存器、符号扩展、分支跳转、除零和有符号溢出符合 ISA 手册；不是仅通过内置镜像

## pa2.klib · 运行时库

讲义：[2.3](../../ics-pa-gitbook/ics2026/2.3.html)、[2.4](../../ics-pa-gitbook/ics2026/2.4.html)。

运行 `./lab check pa2.klib`，该驱动显式链接你的 `string.c/stdio.c` 且禁用编译器 builtin。部分更复杂 cpu-tests 同样依赖 klib，因此应交替完成，而不是以为所有 cpu-tests 都只检查 ISA。

入口：

- [`abstract-machine/klib/src/string.c`](../abstract-machine/klib/src/string.c)
- [`abstract-machine/klib/src/stdio.c`](../abstract-machine/klib/src/stdio.c)

验收目标：

- ./lab check pa2.klib 直接链接学生 klib 而非系统 libc
- 补充边界/重叠 memmove/格式化测试；在 NEMU 上复测

## pa2.trace · 踪迹、DiffTest 与回归

讲义：[2.4](../../ics-pa-gitbook/ics2026/2.4.html)。

已提供 itrace 的宿主反汇编依赖。iringbuf/mtrace/ftrace 等仍按讲义逐项实现；REF 需独立准备，不能拿本模拟器自身冒充参考。

入口：

- [`nemu/src/cpu/cpu-exec.c`](../nemu/src/cpu/cpu-exec.c)
- [`nemu/src/isa/riscv32/difftest/dut.c`](../nemu/src/isa/riscv32/difftest/dut.c)
- [`nemu/src/cpu/difftest/dut.c`](../nemu/src/cpu/difftest/dut.c)
- [`nemu/src/utils/disasm.c`](../nemu/src/utils/disasm.c)

验收目标：

- 阅读 itrace；实现讲义要求的诊断设施
- 使用独立 REF 做 DiffTest；错配必须返回失败；参考模拟器需自行按讲义准备

## pa2.ioe · 时钟、键盘与图形设备

讲义：[2.5](../../ics-pa-gitbook/ics2026/2.5.html)。

需要设备时切换 `./lab configure pa2 --force`；无桌面可先用 `pa2-headless`。使用讲义列出的 am-tests 子测试，真实按键/显示必须人工检查。不要把 native AM 的成功当作 NEMU IOE 的成功。

入口：

- [`abstract-machine/am/src/platform/nemu/ioe/timer.c`](../abstract-machine/am/src/platform/nemu/ioe/timer.c)
- [`abstract-machine/am/src/platform/nemu/ioe/input.c`](../abstract-machine/am/src/platform/nemu/ioe/input.c)
- [`abstract-machine/am/src/platform/nemu/ioe/gpu.c`](../abstract-machine/am/src/platform/nemu/ioe/gpu.c)
- [`nemu/src/device/timer.c`](../nemu/src/device/timer.c)
- [`nemu/src/device/vga.c`](../nemu/src/device/vga.c)

验收目标：

- 切换 pa2 或 pa2-headless 配置；运行 am-tests 的时钟/键盘/图形
- 真实桌面验证按键与图像；音频属于选做，不用 dummy 后端冒充通过

## pa3.cte · 异常与上下文

讲义：[3.1](../../ics-pa-gitbook/ics2026/3.1.html)、[3.2](../../ics-pa-gitbook/ics2026/3.2.html)。

先验证 AM 的自陷测试，再接 Nanos-lite。Context 的字段和 trap.S 的偏移必须共同维护。按讲义在需要时启用 `nanos-lite/include/common.h` 中的 HAS_CTE，不能只改某一层。

入口：

- [`nemu/src/isa/riscv32/include/isa-def.h`](../nemu/src/isa/riscv32/include/isa-def.h)
- [`nemu/src/isa/riscv32/system/intr.c`](../nemu/src/isa/riscv32/system/intr.c)
- [`nemu/src/isa/riscv32/inst.c`](../nemu/src/isa/riscv32/inst.c)
- [`abstract-machine/am/include/arch/riscv.h`](../abstract-machine/am/include/arch/riscv.h)
- [`abstract-machine/am/src/riscv/nemu/cte.c`](../abstract-machine/am/src/riscv/nemu/cte.c)
- [`abstract-machine/am/src/riscv/nemu/trap.S`](../abstract-machine/am/src/riscv/nemu/trap.S)

验收目标：

- CSR/ecall/mret 与异常入口协同；am-tests yield 测试
- 保存恢复完整上下文；明确 mepc 更新责任；NEMU 与 AM 的布局一致

## pa3.loader · ELF 装载和系统调用

讲义：[3.3](../../ics-pa-gitbook/ics2026/3.3.html)。

在 3.3 节获取 Navy 时，基础 newlib/compiler-rt 随其固定快照一同取回。开始需要 Navy 文件镜像时，按讲义启用 `nanos-lite/Makefile` 的 HAS_NAVY，再执行 update。注意目前 loader/syscall 等仍会停在实验留白，框架可编译不等于 dummy 能在 OS 内运行。

入口：

- [`nanos-lite/src/loader.c`](../nanos-lite/src/loader.c)
- [`nanos-lite/src/syscall.c`](../nanos-lite/src/syscall.c)
- [`nanos-lite/src/mm.c`](../nanos-lite/src/mm.c)
- [`navy-apps/libs/libos/src/syscall.c`](../navy-apps/libs/libos/src/syscall.c)

验收目标：

- 从 dummy 到 hello；仅装载 PT_LOAD；清零 BSS
- exit/yield/write/brk 等按讲义实现；非法调用不静默成功

## pa3.fs · 文件系统与 NDL

讲义：[3.4](../../ics-pa-gitbook/ics2026/3.4.html)。

先测普通文件，再测设备文件与 NDL。用确定的文件长度和内容测试 seek/EOF/越界，避免只靠游戏是否显示来判断文件系统。

入口：

- [`nanos-lite/src/fs.c`](../nanos-lite/src/fs.c)
- [`nanos-lite/src/device.c`](../nanos-lite/src/device.c)
- [`navy-apps/libs/libndl/NDL.c`](../navy-apps/libs/libndl/NDL.c)

验收目标：

- 文件 open/read/write/lseek/close 的边界和偏移正确
- /dev/events、/proc/dispinfo、/dev/fb 支持 NDL；多次打开/重定位可验证

## pa3.apps · 多媒体库与批处理应用

讲义：[3.5](../../ics-pa-gitbook/ics2026/3.5.html)。

从 NSlider/NTerm 等较小应用开始。PAL/FCEUX 等外部代码和合法资源不包含在默认验收中；部分原应用 Makefile 仍带上游自动下载逻辑，使用前先阅读，不要盲目 make 所有应用。

入口：

- [`navy-apps/libs/libminiSDL/src/event.c`](../navy-apps/libs/libminiSDL/src/event.c)
- [`navy-apps/libs/libminiSDL/src/timer.c`](../navy-apps/libs/libminiSDL/src/timer.c)
- [`navy-apps/libs/libminiSDL/src/video.c`](../navy-apps/libs/libminiSDL/src/video.c)
- [`navy-apps/libs/libfixedptc/include/fixedptc.h`](../navy-apps/libs/libfixedptc/include/fixedptc.h)

验收目标：

- 依次验证 NDL、miniSDL、NSlider、NTerm，再运行 PAL
- 游戏源码与合法资源需按应用 README 单独取得；不随框架分发商业资源

## pa4.context · 内核线程和协作调度

讲义：[4.1](../../ics-pa-gitbook/ics2026/4.1.html)。

先确认线程主动 yield 后能交替恢复，之后再实现用户进程和参数。RT-Thread 是讲义里的可选分支，不是默认基础环境依赖。

入口：

- [`abstract-machine/am/src/riscv/nemu/cte.c`](../abstract-machine/am/src/riscv/nemu/cte.c)
- [`nanos-lite/src/proc.c`](../nanos-lite/src/proc.c)
- [`nanos-lite/include/proc.h`](../nanos-lite/include/proc.h)
- [`nanos-lite/src/irq.c`](../nanos-lite/src/irq.c)

验收目标：

- kcontext/ucontext 构造；两个线程交替 yield
- 用户进程参数栈和调度后上下文正确；不靠修改全局 PC 模拟调度

## pa4.vme · Sv32 分页和地址空间

讲义：[4.2](../../ics-pa-gitbook/ics2026/4.2.html)、[4.3](../../ics-pa-gitbook/ics2026/4.3.html)。

NEMU、AM、OS 都要协同扩展：当前 `vaddr.c` 仍是上游直通骨架，不会因为写了页表 API 就自动开启虚存。用同一虚拟地址映射不同物理页的进程检验隔离，而不是只看程序有没有打印。

入口：

- [`abstract-machine/am/src/riscv/nemu/vme.c`](../abstract-machine/am/src/riscv/nemu/vme.c)
- [`nemu/src/memory/vaddr.c`](../nemu/src/memory/vaddr.c)
- [`nemu/src/isa/riscv32/system/mmu.c`](../nemu/src/isa/riscv32/system/mmu.c)
- [`nemu/src/isa/riscv32/include/isa-def.h`](../nemu/src/isa/riscv32/include/isa-def.h)
- [`nanos-lite/src/mm.c`](../nanos-lite/src/mm.c)
- [`nanos-lite/src/loader.c`](../nanos-lite/src/loader.c)

验收目标：

- protect/map/ucontext；虚拟内存路径真实调用 MMU
- 两个用户进程拥有隔离映射；跨页访问正确；brk 按页映射；TLB 选做按讲义处理

## pa4.preempt · 时钟中断、抢占与栈切换

讲义：[4.4](../../ics-pa-gitbook/ics2026/4.4.html)。

只有不主动 yield 的程序仍能切换，才算真正抢占。按讲义分别验证中断允许位、上下文恢复、地址空间切换以及内核/用户栈，不能让定时器仅“打印一行”冒充调度。

入口：

- [`nemu/src/isa/riscv32/system/intr.c`](../nemu/src/isa/riscv32/system/intr.c)
- [`nemu/src/device/intr.c`](../nemu/src/device/intr.c)
- [`abstract-machine/am/src/riscv/nemu/cte.c`](../abstract-machine/am/src/riscv/nemu/cte.c)
- [`abstract-machine/am/src/riscv/nemu/trap.S`](../abstract-machine/am/src/riscv/nemu/trap.S)
- [`nanos-lite/src/irq.c`](../nanos-lite/src/irq.c)
- [`nanos-lite/src/proc.c`](../nanos-lite/src/proc.c)

验收目标：

- 中断屏蔽和 mstatus 恢复正确；不主动 yield 也能抢占
- 内核/用户栈切换与 CTE 重入验证；hello 与 NTerm/游戏可分时运行

## pa4.showcase · 整机展示及可选扩展

讲义：[4.5](../../ics-pa-gitbook/ics2026/4.5.html)。

先完成必做展示，再选择音频、磁盘、ONScripter/NWM 等扩展。它们依赖额外应用和资源；工程工具没有把“资源未下载”与“实验已通过”混为一谈。

入口：

- [`navy-apps/libs/libminiSDL/src/audio.c`](../navy-apps/libs/libminiSDL/src/audio.c)
- [`abstract-machine/am/src/platform/nemu/ioe/audio.c`](../abstract-machine/am/src/platform/nemu/ioe/audio.c)
- [`abstract-machine/am/src/platform/nemu/ioe/disk.c`](../abstract-machine/am/src/platform/nemu/ioe/disk.c)
- [`nemu/src/device/audio.c`](../nemu/src/device/audio.c)
- [`nemu/src/device/disk.c`](../nemu/src/device/disk.c)

验收目标：

- 先完成必做应用展示，再选择音频/磁盘/ONScripter/NWM
- 真实桌面手工验收；外部应用和资源不作为默认 smoke 的前提

## 学习记录建议

每完成一个阶段再自行提交，提交说明写清楚实现和验证内容。编译工具不会替你操作 Git。
保留失败用例、预期与实际状态，优先修复第一个确定的不一致，不用大段日志代替分析。

本轮本地讲义的目录是 PA0–PA4；首页提及性能优化不等于本目录提供了 PA5 的完整讲义。
这里没有虚构额外 PA5，也没有声称替你完成报告中的思考题。
