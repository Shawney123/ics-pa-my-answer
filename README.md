# 计算机系统实验

配套讲义：<https://shawney123.github.io/ics-pa-gitbook/ics2026/>

> **RV32 参考实现**：`codex/riscv32-answer` 已包含 PA0–PA4 主线源码及依赖，
> 无需重新执行 `init.sh`。从根目录运行 `./tools/rv32-selftest.sh`，或查看
> [分章提交、四进程展示与验收说明](docs/riscv32-answer.md)。以下初始化说明面向练习仓库。

保留 PA0–PA4 的实验步骤和练习。客户机可以选择
**x86、MIPS32、RV32、RV64、LoongArch32r**，以 NEMU 原来的 `.config` / menuconfig 为准。
主仓库只提供初始化脚本、工程工具和文档，不预装实验项目源码。
在 **PA0** 按步骤获取 `nemu`、`abstract-machine`、`fceux-am`，后续项目到对应章节再获取。

## 从 PA0 开始

```bash
git clone https://github.com/Shawney123/ics-pa.git ics-pa
cd ics-pa
./lab projects                   # 此时尚未获取任何实验项目
bash init.sh nemu
bash init.sh abstract-machine
./lab projects
./lab arch
./lab configure pa1 --isa riscv32  # 可换 ISA；也可 ./lab menuconfig
./lab doctor
./lab test
./lab smoke
./lab clangd --check
./lab run
```

主仓库私有，克隆需要你的账号权限。`init.sh nemu` 从独立仓库下载 NEMU；
`init.sh abstract-machine` 获取 AM 及配套的 FCEUX-AM。首次执行会下载并显示 `READY`；
重复执行显示 `KEEP`，不覆盖已有目录。具体步骤见讲义 [0.6 获取实验代码](https://shawney123.github.io/ics-pa-gitbook/ics2026/0.6.html)。
本机 SSH 22 端口不可达时，可用 HTTPS 或 GitHub SSH over 443：

```bash
git clone -c core.sshCommand='ssh -i ~/.ssh/github -o IdentitiesOnly=yes -o HostKeyAlias=github.com' \
  ssh://git@ssh.github.com:443/Shawney123/ics-pa.git ics-pa
```

密钥路径按自己的设置调整。依赖清单见 [环境指南](docs/arch-linux.md)，编辑器配置见
[clangd 指南](docs/clangd.md)。初次配置默认 RV32，已有配置不会被工具静默覆盖。

## 按讲义逐步获取项目

| 位置 | 在工程根目录执行 | 新增项目 |
| --- | --- | --- |
| PA0，0.6 | 上面的两个 init 命令 | nemu、abstract-machine、fceux-am |
| PA1，1.1 | `bash init.sh am-kernels` | am-kernels |
| PA2，2.2 | 可重复上面的命令 | 保留 PA1 的 am-kernels |
| PA3，3.3 | `bash init.sh nanos-lite` | nanos-lite |
| PA3，3.3 | `bash init.sh navy-apps` | navy-apps，含固定 newlib/compiler-rt |

每次取回项目后运行 `./lab clangd`，让 VS Code 索引新源码。初期缺失的项目会跳过；
需要后续项目的构建或验收会提示对应章节及初始化命令，不会提前下载它们。
`./lab fetch all` 是明确提前获取全部项目的高级入口，正常分阶段学习无需执行。

各项目源码分别发布于：

- <https://github.com/Shawney123/nemu>
- <https://github.com/Shawney123/abstract-machine>
- <https://github.com/Shawney123/fceux-am>
- <https://github.com/Shawney123/am-kernels>
- <https://github.com/Shawney123/nanos-lite>
- <https://github.com/Shawney123/navy-apps>

下载使用 `upstream.lock.json` 中固定 commit + SHA256。已应用兼容补丁的快照不会再次打补丁。
取回的是普通目录，没有子模块或嵌套 `.git`；你可以手动 `git add am-kernels` 等保存基础代码和实验。
已存在的目录永远保留，不以 init/fetch 重置学生修改。

## 阅读与操作

完成 PA0 初始化后的目录结构：

```text
ics-pa/
├── nemu/                  # PA0 起：硬件模拟器
├── abstract-machine/      # PA0 起：AM 与待实现的 klib
├── fceux-am/              # PA0 起：AM 配套扩展
├── lab / init.sh          # 日常入口 / 原讲义兼容入口
├── tools/                 # 构建、下载、架构选择、clangd 工具
├── tests/                 # 工程回归与公开实验用例
├── docs/                  # 阅读导航与阶段地图
├── patches/               # 可复现的工程兼容补丁
└── upstream.lock.json     # 固定源码来源和校验值
# PA1 再出现 am-kernels/；PA3 再出现 nanos-lite/、navy-apps/
```

沿用讲义的路径、接口名和项目边界。简易调试器内部拆分了输入、分发、词法和实验算法入口，
见 [代码地图](docs/architecture.md)。完整学习路线见 [roadmap](docs/roadmap.md)，
留白约定见 [exercises](docs/exercises.md)。

```bash
./lab stages
./lab todo pa1.debugger
./lab check --list                 # 按具体练习列出独立测试
./lab check pa1.debugger --case si # 刚实现 si 就能检查
./lab check pa1.expr --case number # 无需等整个表达式阶段写完
./lab check pa1.expr              # 整组公开用例，初始应失败
./lab check pa2.cpu --case dummy  # 获取 am-kernels 并完成相关练习后使用
./lab build am                   # AM 跟随当前 ISA
./lab build nanos                # PA3 获取 Nanos 后使用
./lab build navy-dummy            # PA3 获取 Navy 后使用
```

直接执行讲义里的 make 命令时，当前终端先运行：

```bash
eval "$(./lab env)"
make -C nemu menuconfig
# 到 1.1 节获取 am-kernels 后：
make -C am-kernels/tests/am-tests ARCH=native mainargs=k run
```

根目录的 `make` / `make build` 默认直接调用 NEMU 的 Makefile；工具帮助用 `make help` 或 `./lab --help`。
根目录执行 `make clean` 等价于 `make -C nemu clean`，仅清理 NEMU 构建产物，保留源码和 `.config`；未初始化 NEMU 时不下载任何项目。
阅读 1.3 节的编译命令时，在根目录执行：

```bash
make -C nemu -nB  # 明确检查 NEMU；也可 cd nemu 后执行 make -nB
make -nB         # 根目录默认构建 NEMU，也会展开真实编译命令
```

`-n` 打印通常将执行的配方，`-B` 强制重新考虑目标，便于观察已构建文件的编译命令。
编译参数以你当前的 `nemu/.config` 为准，不要求与讲义示例逐字相同。
递归 `$(MAKE)` 在 `-n` 下仍会进入子 Make，以打印子项目配方；Makefile 解析中的 `$(shell ...)`
和配置检查仍可能执行，因此它不等于任意 Makefile 的完全无副作用预览。

不修改 `.bashrc` / `.zshrc`。切换架构、设备配置、移动工程或获取新项目后刷新 clangd。
LoongArch32r 客户机 ABI 不受 LLVM 支持，使用 `./lab clangd --host-only`。

## 代码格式

C/C++ 代码通过根目录 `.clang-format` 使用 Google 风格，缩进和 Tab 显示宽度均为 4，使用空格缩进，
保留现有头文件包含顺序和注释换行。
部分上游头文件依赖包含顺序，因此关闭自动排序。安装 `clang-format` 后执行：

```bash
make format        # 格式化已跟踪和新加入的 C/C++ 源码
make format-check  # 只检查格式，适合提交前运行
```

本次使用 clang-format 23.1.5；请使用支持 `.clang-format-ignore` 的版本。
第三方 Kconfig 工具、libgcc 和 MMC 头文件、内嵌 ROM 数据和生成文件保持原格式。汇编文件不参与格式化。
VS Code 中 C/C++ 的格式化由 clangd 读取同一份配置，关闭自动检测缩进以固定为 4 格。
`.clangd` 中的 `Documentation.CommentFormat: Markdown` 让悬停和补全说明按 Markdown 解析，
支持加粗、行内代码和列表等写法；修改后可执行 VS Code 的 `clangd: Restart language server`。

## 保存实验进度

用 `git status` 和 `git diff` 检查修改，再手动提交。可以按阶段建立分支，笔记与失败用例也可纳入版本管理。
原作者、许可证和源码来源见 [provenance](docs/provenance.md)。
`./lab export ../my-lab --bundle ../my-lab.bundle` 可导出当前状态的独立单提交副本。

`smoke` 通过不代表 ISA、klib 或操作系统功能已完成。x86 内置程序会触发初始的寄存器练习断言。
已验证范围和工具链限制见 [验证记录](docs/verification.md)。

逐项用例、依赖、结果与日志说明见 [边做边测](docs/testing.md)。
