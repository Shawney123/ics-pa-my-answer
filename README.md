# ICS2026：Arch Linux 自学实验框架

这是一份基于南京大学 ICS2026 讲义与官方未完成框架的**自学改造版**，默认路线为
**x86_64 Arch Linux 宿主**。客户机可自行选择 **x86、MIPS32、RV32、RV64、LoongArch32r**；
首次配置默认 RV32，之后以原来的 NEMU menuconfig 为准。

**已完成的是工程基础设施与兼容性改造，不是 PA1–PA4 的实验答案。**
没有放入完整答案再用开关遮住：关键算法仍由你实现，公开验收用例不会替你完成实验。
原始讲义保留在旁边的 `ics-pa-gitbook/ics2026`，未作修改。

## 从这里开始

```bash
git clone https://github.com/Shawney123/ics2026-lab.git
cd ics2026-lab
./lab arch                 # 查看支持的架构
./lab configure pa1 --isa riscv32  # 可改成 x86 / mips32 / riscv64 / loongarch32r
./lab doctor               # 检查依赖，不安装软件，不要求 sudo
./lab smoke                # 编译并验证已提供的基础设施
./lab test                 # 验证工程工具，不依赖你是否写完 PA
./lab clangd               # 为 VS Code 生成准确的宿主/所选 ISA 编译数据库
./lab stages               # PA0–PA4 学习路线
./lab todo pa1.debugger    # 当前阶段要修改哪些文件
./lab run                  # 进入 NEMU：先试 help、help si、q
```

仓库包含全部基础源码；不需要再次下载，也不需要执行 `source ~/.bashrc`。
`./lab` 总是以自身所在目录定位工程，不依赖当前工作目录或过去设置的环境变量。

如果依赖不全，先阅读 [Arch 环境指南](docs/arch-linux.md)。
VS Code 红线/补全配置、刷新方法和仍需保留的真实诊断见 [clangd 指南](docs/clangd.md)。

## 阅读顺序

1. [自己选择架构](docs/architectures.md)：menuconfig、工具链与 AM/Navy 构建。
2. [架构与代码阅读导航](docs/architecture.md)：分层关系、调用链、重构边界。
3. [按讲义推进实验](docs/roadmap.md)：每一阶段的入口、检查和完成标准。
4. [留白策略与测试约定](docs/exercises.md)：哪些已提供、哪些要自己写。
5. [当前验证结果与限制](docs/verification.md)：真实测过什么，哪些不能宣称已通过。
6. [源码版本与许可证说明](docs/provenance.md)：固定版本、恢复缺失源码的方法。

## 目录组织

```text
ics2026/
├── lab                       # 唯一日常入口（Python 标准库）
├── Makefile                  # make doctor/smoke/test 等快捷方式
├── init.sh                   # 兼容讲义的初始化命令，不修改个人配置
├── upstream.lock.json        # 官方仓库、固定 commit 和源码包 SHA256
├── docs/                     # 中文代码地图与 PA0–PA4 路线
├── tests/                    # 工具回归测试 + 少量公开实验验收用例
├── tools/lab.py              # 下载、构建、依赖诊断和检查的宿主工具
├── patches/                  # 工程改造补丁，不包含实验答案
├── nemu/                     # 硬件模拟器：CPU、内存、设备、调试器
├── abstract-machine/         # AM 运行环境 + 待实现的 klib
├── am-kernels/               # 官方 cpu-tests/am-tests 等客户程序
├── nanos-lite/               # 待实现的教学 OS
├── navy-apps/                # 用户库和应用框架；内含固定 newlib/compiler-rt
└── fceux-am/                 # 官方扩展程序框架，不附游戏 ROM
```

刻意不把官方子项目统一挪到 `src/`，也不重命名 `cpu_exec`、`isa_exec_once`、`expr` 等
讲义使用的接口：**讲义中的路径和搜索关键字尽量仍然有效**。
主要源码拆分发生在简易调试器内部，详见架构文档。

## 继续使用讲义里的 make 命令

`lab` 已自动传递环境变量。如需直接操作子项目，当前终端执行一次：

```bash
eval "$(./lab env)"           # bash/zsh；只影响当前终端
make -C nemu menuconfig     # 原来的架构与选项选择方式
./lab build am             # 读取当前配置，构建对应 ISA 的 AM 镜像
./lab build nanos          # Nanos-lite 同样跟随选择
./lab build navy-dummy     # Navy 同样跟随选择
make -C am-kernels/tests/am-tests ARCH=native mainargs=k run
```

这些设备预设保留当前 ISA；用 `--isa` 可同时换架构。切换设备配置会覆盖你自己的 NEMU 配置，因此必须显式确认：

```bash
./lab configure pa2-headless --force  # 无窗口的设备框架
./lab configure pa2 --force           # 桌面图形；音频/磁盘默认关闭
./lab configure pa1 --force           # 回到无设备起点
```

## 实验检查不是工程检查

```bash
./lab check pa1.expr                  # 表达式公开用例；初始状态应该失败
./lab check pa2.cpu --case dummy      # 第一个真正的 C 客户程序；初始状态应该失败
./lab check pa2.cpu                   # 全部官方 cpu-tests
./lab check pa2.klib                  # 直接检查你写的 klib；初始状态应该失败
./lab check pa4.preempt               # 显示手工标准，返回 2，不伪称通过
```

`smoke` 通过 ≠ ISA、klib、OS 或游戏已经实现。
当前为实验留白出现的 `LAB_TODO`、`please implement me`、`Not implemented` 是预期行为。

## 重要边界

- 独立仓库从一个初始提交开始，不继承上游 Git 历史；以后每个提交都可以围绕你自己的实验。
- 没有修改 Git 全局配置、shell 启动文件或系统软件包；日常构建不会自动提交。
- 本地工程默认关闭官方自动 Git 跟踪，且不包含远程提交脚本入口。
  **如果用于正式课程提交，必须先向教师确认要求**；不能把这个版本直接当作原版提交框架。
- 源码与工程改造已收进初始基线；之后的实验实现由你在自己的分支中提交。
- 本轮没有完成/隐藏整套实验答案；也没有宣称游戏、分页或抢占调度端到端通过。
- 图形、键盘、音频和游戏资源仍需真实桌面与合法资源人工验收；不分发商业游戏数据。

## Git、拉取与恢复源码

这是独立仓库，不是官方历史的 fork。源码来源、固定版本和许可证仍保留在
`upstream.lock.json` 与 [来源说明](docs/provenance.md)，不会出现在 `git log` 的历史提交中。

```bash
git log --oneline                 # 第一次克隆只有一个干净的基线提交
git switch -c my-pa1              # 自己的实验分支
git add nemu/src/monitor/sdb
git commit -m "Implement debugger commands"
git fetch origin                 # 获取本仓库后续的工程更新
# main 没有本地分叉时：git switch main && git pull --ff-only
./lab fetch all                  # 恢复缺失的基础项目，不覆盖已存在目录
```

本仓库私有，HTTPS/SSH 克隆均需要你的 GitHub 账号具备权限。后续上游课程源码不会自动覆盖实验；
`fetch` 按 lock 恢复固定版本，`git pull` 更新的是这个独立仓库。需要任意上游新分支时，建议
在独立目录 `git clone` 对应官方项目、审阅 diff 后再移入需要的变更，避免一键更新冲掉答案。

若还想导出另一份只有一个提交的学习起点，或离线复制：

```bash
./lab export ../another-lab --bundle ../another-lab.bundle
git clone ../another-lab.bundle ../offline-lab
```

导出保留当前源码（包括未提交修改），排除被忽略的构建产物，不改原仓库历史。
开始做题后导出会包含你已写的代码；初始无答案框架以远程基线为准。
