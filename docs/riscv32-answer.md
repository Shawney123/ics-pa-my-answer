# RV32 参考实现

`codex/riscv32-answer` 从 `bfc790c` 分出，按 [ICS 2026 讲义](https://shawney123.github.io/ics-pa-gitbook/ics2026/) 推进。
用 `git log --reverse --oneline bfc790c..HEAD` 查看每一步，用 `git show <提交号>` 看对应改动。
源码和 Navy 的 newlib、compiler-rt 已纳入 Git。无需再次初始化项目。

| 讲义 | 主要提交 | 内容 |
| --- | --- | --- |
| PA0、1.1 | `e055704`、`c69fc10` | 导入基础工程、AM 和客户机用例 |
| 1.3–1.7 | `fccbea6`、`88cdb2e`、`e03d316` | 调试命令、表达式与监视点 |
| 2.1–2.3 | `cce22ea`、`7db3bd4`、`c793708`、`4055588` | RV32IM、字符串和格式化输出 |
| 2.4–2.5 | `8ef9b30`、`b443e98`、`5113d67` | 跟踪、QEMU 对照、时钟、键盘和显存 |
| 3.1–3.3 | `0d22c33`、`1fb0aca`、`dcabd53`、`4113717` | CSR、CTE、ELF、系统调用和普通文件 |
| 3.4–3.5 | `c54512a`、`6b64b13`、`0fdfec5` | 设备文件、NDL、miniSDL、定点数、NTerm |
| 4.1–4.3 | `635bdf3`、`8548dd1`、`2c00300` | 上下文、参数、execve、Sv32、分页堆栈 |
| 4.4–4.5 | `c0aaae1`、`7224ced`、`4789042` | 抢占、进程独立文件描述符、双进程自测与四进程展示 |

## 从干净副本运行

在 Linux 安装[宿主依赖](arch-linux.md)和 `riscv64-linux-gnu` 工具链（包括 G++）。在仓库根目录运行：

```bash
./lab doctor
MAKEFLAGS=-j8 ./tools/rv32-selftest.sh
```

没有 `nemu/.config` 时脚本选择 `pa2-headless`。若已有不兼容配置，脚本会停止；
确认可以替换本地配置后再执行 `./lab configure pa2-headless --isa riscv32 --force`。
第一次构建需要编译 newlib。脚本依次启动 `dummy`、`file-test`、`cpp-test` 和 `selftest`，
要求每次均正常退出。日志位于 `nanos-lite/build/rv32-selftest/`。

`selftest` 在两个地址空间运行同一个程序。两者用相同的虚拟地址保存不同数据，
执行跨页的非对齐读写，在无主动让出的循环后分别检查数据和文件偏移。
还会检查画布、事件、定点数、计时、`execve` 的参数及环境。
预期出现 `PASS A`、`PASS B`、`EXEC PASS` 和两个非零的 `timer preemptions`，先后顺序不固定。

## 桌面展示

在可打开 SDL 窗口的桌面上运行。第一行会替换本地 NEMU 配置。

```bash
./lab configure pa2 --isa riscv32 --force
eval "$(./lab env)"
make -C nanos-lite ARCH=riscv32-nemu update
make -C nanos-lite ARCH=riscv32-nemu run mainargs=showcase NEMUFLAGS=-b
```

F1 对应菜单，F2 和 F3 各有自己的 NTerm。可在一个终端输入 `echo one`，切换到另一个终端输入
`echo two`，再切回确认内容保留。后台 `hello` 向宿主串口输出，前台和后台按 4:1 分配时间片。
在菜单中按 `1` 可执行文件测试，退出后该进程回到 NTerm。更改用户程序后要重新执行 `update`。

省略 `mainargs` 只启动一个前台终端；`multi` 同时运行 NTerm 和 `hello`；
`mainargs=/bin/file-test` 等绝对路径按单次批处理方式运行，退出时停机。

## 验收和边界

- `./lab test` 和 `./lab smoke` 检查工程工具及基础构建。`./lab check --list` 列出实验用例；
  逐项使用 `./lab check 阶段 --case 名称`。`MANUAL` 需要人工验收，不算自动通过。
- PA2 的 QEMU 对照需要 `qemu-system-riscv32`。在 `./lab menuconfig` 中启用 DiffTest，选择 QEMU，
  然后用 `make -C nemu run ARGS=-b IMG=/绝对路径/客户机.bin` 对照通用寄存器和 PC。
  该参考端不支持注入硬件中断，运行 PA4 前请关闭 DiffTest。
- 本实现遵循实验的简化特权模型。Sv32 提供不同进程的地址映射，但不是完整的用户态安全隔离；
  无效映射触发断言。物理页顺序分配，退出或替换进程时不回收，持续执行 `exec-test` 会耗尽内存。
- 展示使用随仓库提供的菜单和终端。外部游戏、幻灯片资源、选做音频、磁盘及窗口管理器不在默认验收范围内。
