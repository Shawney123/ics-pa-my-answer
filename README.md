# ICS2026：Arch Linux 个人自学实验

配套讲义：<https://Shawney123.github.io/ics2026-guide/ics2026/>

基于 NJU 官方未完成框架，保留 PA0–PA4 的实验步骤和练习。客户机可以选择
**x86、MIPS32、RV32、RV64、LoongArch32r**，以 NEMU 原来的 `.config` / menuconfig 为准。
主工程从 **PA0** 开始：只有 `nemu`、`abstract-machine`、`fceux-am` 三个项目。
工程工具可以提前保留，后续项目到讲义对应章节再获取。

## 从 PA0 开始

```bash
git clone https://github.com/Shawney123/ics2026-lab.git ics2026
cd ics2026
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

主仓库私有，克隆需要你的账号权限。两个初始化命令会检查已包含的 PA0 源码，不覆盖修改。
本机 SSH 22 端口不可达时，可用 HTTPS 或 GitHub SSH over 443：

```bash
git clone -c core.sshCommand='ssh -i ~/.ssh/github -o IdentitiesOnly=yes -o HostKeyAlias=github.com' \
  ssh://git@ssh.github.com:443/Shawney123/ics2026-lab.git ics2026
```

密钥路径按自己的设置调整。Arch 包清单见 [环境指南](docs/arch-linux.md)，编辑器配置见
[clangd 指南](docs/clangd.md)。初次配置默认 RV32，已有配置不会被工具静默覆盖。

## 按讲义获取后续项目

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

后续源码分别发布于：

- <https://github.com/Shawney123/ics2026-am-kernels>
- <https://github.com/Shawney123/ics2026-nanos-lite>
- <https://github.com/Shawney123/ics2026-navy-apps>

下载使用 `upstream.lock.json` 中固定 commit + SHA256。已应用兼容补丁的快照不会再次打补丁。
取回的是普通目录，没有子模块或嵌套 `.git`；你可以手动 `git add am-kernels` 等保存基础代码和实验。
已存在的目录永远保留，不以 init/fetch 重置学生修改。

## 阅读与操作

```text
ics2026/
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
./lab check pa1.expr              # 初始应失败：实验仍由你完成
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

不修改 `.bashrc` / `.zshrc`。切换架构、设备配置、移动工程或获取新项目后刷新 clangd。
LoongArch32r 客户机 ABI 不受 LLVM 支持，使用 `./lab clangd --host-only`。

## 个人学习与 Git

NJU 的自动开发跟踪、学号/姓名变量、课程提交及打包入口已关闭。NEMU 编译、运行、GDB
规则中的跟踪调用也已移除。不会自动 stage、commit、push 或上传任何作业记录。
可以按自己的习惯手动保存：

```bash
git switch -c pa0
# 写自己的笔记或代码后：
git status
git diff
git add notes/pa0.md
git commit -m "Record PA0 learning notes"
```

不继承 NJU 上游历史。主仓库保留自学框架维护记录，三个后续仓库各从一个干净基线开始；
来源、原作者和许可仍保留，详见 [provenance](docs/provenance.md)。你的实验分支可保持私有。
还可 `./lab export ../my-lab --bundle ../my-lab.bundle` 导出当前状态的独立单提交副本。

`smoke` 通过不代表 ISA、klib、OS 或游戏已实现。默认 RV32 工程路径已验证；x86 内置程序仍会
触发原来的寄存器练习断言。MIPS/Loong 客户机工具链和真实桌面设备仍需自行验证，详见
[验证记录](docs/verification.md)。没有加入完整答案或用开关藏答案。
