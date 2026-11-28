# 自己选择架构

架构选择保留上游 NEMU 的 Kconfig 机制。`nemu/.config` 是当前选择的唯一来源；
`lab` 没有额外的 ISA 状态文件，也不会把菜单里选择的架构偷偷改回 RV32。
首次没有配置时默认 RV32，之后修改 PA 设备预设会保留当前 ISA，除非显式指定 `--isa`。

## 选择与构建

```bash
./lab arch                              # 支持列表与当前选择
./lab configure pa1 --isa x86            # 首次配置，例如 x86
./lab menuconfig                        # 原来的交互菜单，也可以 make -C nemu menuconfig
./lab build                             # 编译当前选择的 NEMU
./lab build am                          # 对应 ISA 的 AM/NEMU 镜像
./lab build nanos                       # 对应 ISA 的 Nanos-lite
./lab build navy-dummy                  # 对应 ISA 的 Navy 测试程序
./lab clangd                            # 根据当前选择重建编辑器参数
./lab run                               # 运行当前 ISA 的 NEMU
```

已有 `.config` 时，`configure` 默认拒绝覆盖；想整体应用另一套预设时显式指定：

```bash
./lab configure pa2-headless --isa riscv64 --force
./lab configure pa1 --force              # 保留刚选的 RV64，只换设备预设
```

支持的 NEMU ISA：`x86`、`mips32`、`riscv32`、`riscv64`、`loongarch32r`。
同一个工作区可以切换，输出目录按 ISA/ARCH 分开。NEMU 编译完成不代表该 ISA 的
学生寄存器、指令、异常和 MMU 已实现。切换后的测试不应复用另一 ISA 的成功结论。

也可以完全按讲义显式调用原命令，使用 AM 的其他平台：

```bash
eval "$(./lab env)"
make -C nemu menuconfig
make -C nemu
make -C am-kernels/tests/am-tests ARCH=x86-nemu
make -C navy-apps/tests/dummy ISA=x86
./lab build am --arch native
./lab build nanos --arch native
./lab build am --arch x86-qemu           # 要自行准备 QEMU 与相应工具
```

`--arch` 对 am/nanos 是 AM 的 `ARCH`，对 navy-dummy 是 Navy 的 `ISA`。
它只控制这次客户程序构建，不会改 NEMU `.config`。需要运行客户镜像时，必须使用匹配 ISA 的 NEMU。
历史入口 `am-native`、`am-riscv32`、`nanos-native`、`nanos-riscv32` 仍可使用。
`./lab build nemu` 允许原来的共享库目标；`run/check` 则要求宿主可执行 ELF，避免把 `.so` 当程序启动。

## Arch Linux 工具链

| 选择 | AM ARCH | 客户代码编译器默认值 | 当前主机验证边界 |
| --- | --- | --- | --- |
| x86 | x86-nemu | gcc/g++ + `-m32`、系统 binutils | 见 verification；寄存器实验仍留白 |
| mips32 | mips32-nemu | mips-linux-gnu-gcc | NEMU 可在宿主构建；客户工具链需另备 |
| riscv32 | riscv32-nemu | riscv64-linux-gnu-gcc + RV32 ABI | 基础构建路线已验证 |
| riscv64 | riscv64-nemu | riscv64-linux-gnu-gcc | 基础构建路线已验证 |
| loongarch32r | loongarch32r-nemu | loongarch32r-linux-gnusf-gcc | NEMU 可在宿主构建；课程专用客户工具链需另备 |

NEMU 模拟器本身始终是宿主程序，不需要对应客户机交叉 GCC。`./lab doctor` 会检查**当前 ISA**
的交叉工具链和 Capstone 编译接口；不会要求所有 ISA 的工具链同时安装。
不同 ISA 的依赖不能靠设置一个全局 `CROSS_COMPILE` 混用。

x86 AM 原来的 `x86_64-linux-gnu-` 前缀不适合 Arch 的系统 binutils 命名；已改为默认无前缀，
继续使用 `-m32`。真正的跨宿主环境可显式设置 `CROSS_COMPILE`。
其他 ISA 仍遵循上游脚本的前缀。不是所有脚本都支持同样的覆盖方式，直接操作时阅读对应 `.mk`。

## clangd 和讲义导航

`./lab clangd` 同时调整 AM 的 `ARCH_H`、客户 ABI、Navy 头文件与目标，NEMU 仍按宿主解析。
原来写死 RV32 的 `.clangd` 已移除。数据库基于 Make 参数，客户条目使用 Clang 前端与目标参数，
它是编辑器数据库，不是拿来替代 GCC 构建的脚本。

LLVM 当前不能准确表示课程的 **LoongArch32r** ABI。选择它时 `./lab clangd` 会明确拒绝生成
误导的客户机参数；可运行 `./lab clangd --host-only` 查看 NEMU/native AM，客户程序用课程 GCC 检查。
没有用 LoongArch64 冒充 LoongArch32r。x86/MIPS/RISC-V 的参数支持与实际检查情况见验证文档。

路线文档中的 `riscv32`、`riscv` Context 等仍是默认例子。`lab todo/stages` 保留讲义的学习主题；`todo` 的源码路径会跟随当前 ISA。
选其他 ISA 时，寄存器、指令和异常入口对应 `nemu/src/isa/<ISA>/` 及
`abstract-machine/am/src/<ISA目录>/nemu/`，MIPS 的 AM 目录名为 `mips`，LoongArch 为 `loongarch`。

Arch 当前的 Capstone 5 没有 LoongArch 解码接口；LoongArch32r 的系统 Capstone 路径会
明确提示并输出 `.word 0x...` 原始指令，避免选择该 ISA 后连模拟器都无法构建。
这不是实现了指令反汇编；若使用有 LoongArch 支持的课程 Capstone，则保留它原来的解码路径。
