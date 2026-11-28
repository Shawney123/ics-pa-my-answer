# 架构：先知道站在哪一层

## 1. 一个系统，不是几个无关作业

```text
                    用户进程（PA3–PA4）
           navy-apps/apps + newlib/libos/NDL/miniSDL
                              │ 系统调用
                    nanos-lite 教学 OS
                装载 / 文件 / 设备 / 调度 / 内存
                              │ AM API
                  abstract-machine + klib
                    TRM → IOE → CTE → VME
                              │ 指令 / MMIO
                         NEMU 模拟硬件
             monitor → CPU → ISA ↔ 内存 / 设备 / MMU
                              │
                  Arch Linux 宿主与 SDL2/Readline
```

PA2 之前，裸机程序直接使用 AM，没有 Nanos-lite。`ARCH=native` 则是另一条后端：
AM 借助 Linux 实现功能，**不经过 NEMU**。所以 native 上能运行不等于模拟器已经正确。

## 2. NEMU 的第一条阅读链

保持原 API 和主目录：

```text
src/nemu-main.c
  └─ init_monitor()       src/monitor/monitor.c：宿主配置、镜像、初始化
  └─ engine_start()      src/engine/interpreter/init.c
      └─ sdb_mainloop()  src/monitor/sdb/sdb.c：交互/批处理生命周期
          └─ cpu_exec() src/cpu/cpu-exec.c：推进客户机状态
              └─ execute() → exec_once()
                  └─ isa_exec_once()  src/isa/riscv32/inst.c
                      ├─ inst_fetch() → vaddr_ifetch() → paddr_read()
                      ├─ decode_exec()：译码与指令语义
                      └─ 更新 snpc/dnpc/PC
```

先用 `rg 'cpu_exec|isa_exec_once' nemu` 顺着调用读，不必一次读完四种 ISA。
具体 PC 语义和指令编码仍按讲义 2.2 与 ISA 手册自己推导。

## 3. 调试器拆分

原框架把输入、解析、命令表都放在 `sdb.c`，表达式骨架放在 `expr.c`。
现在让每个文件只有一个明确职责：

| 文件（均位于 `nemu/src/monitor/sdb/`） | 职责 | 当前状态 |
|---|---|---|
| `sdb.c` | Readline、历史、批处理和内存释放 | 提供的基础设施 |
| `command.c` | 命令表、空白处理、help/c/q、路由 | 提供的基础设施 |
| `commands.c` | si/info/x/p/w/d 的实际功能 | **学生实验区** |
| `lexer.c` | POSIX regex 初始化与词法扫描骨架 | **学生实验区** |
| `token.h` | Token 类型、共享数组的约定 | **学生实验区** |
| `expr.c` | 递归求值与表达式 API | **学生实验区** |
| `watchpoint.c` | 监视点池、链表和检查逻辑 | **学生实验区** |
| `sdb.h` | 供相邻模块使用的小型公共接口 | 接口边界 |

### 参数所有权

- `readline()` 返回的行由 `sdb_mainloop()` 释放。
- `sdb_dispatch()` 原地拆分命令，去掉参数两端空白，不破坏参数内部的空格。
- `cmd_*(char *args)` 接收完整的参数字符串或 `NULL`，参数只在本次调用中有效。
- 需要长期保存的监视点表达式必须由你的实现自行管理生命周期。
- handler 返回 0 继续交互；退出使用 -1。用户输入错误不应被当成退出命令。
- 不再依赖 `strtok(NULL, ...)` 的隐含全局状态，`help` 的参数由显式传入决定。

**对照讲义的唯一主要变化**：
讲义让你在 `sdb.c` 增加命令，现在在 `commands.c` 实现已登记的 handler；
让你在 `expr.c` 添加 token/regex，现在分别在 `token.h`/`lexer.c` 添加。
求值仍在 `expr.c`，其签名不变。

## 4. 后续模块不做为了“整齐”而重命名

- `abstract-machine/am/include/am.h`：阅读层间契约。
- `abstract-machine/am/src/platform/nemu/ioe/`：设备的 AM 视角。
- `abstract-machine/am/src/riscv/nemu/`：异常入口、上下文、虚存。
- `abstract-machine/klib/src/`：自己实现的字符串、内存、格式化库。
- `nanos-lite/src/`：保留讲义中的 `loader.c/fs.c/syscall.c/proc.c/mm.c` 分工。
- `navy-apps/libs/`：libos → NDL → miniSDL，勿把系统调用、设备协议与绘图混写。

重构边界遵循“宿主工具与客户代码分开，接口与实现分开，测试与答案分开”，而不是
预先替你实现分页、调度或拆出一套与讲义不同的 CPU 框架。

## 5. 配置、构建与源码的边界

- 源码与资源进入普通 Git 工作区；不再被原框架“仅跟踪若干扩展名”的忽略规则漏掉。
- `build/`、自动配置头、运行日志等是可再生物，不进 Git。
- NEMU 的 Kconfig 仍可使用；`lab` 的三个 defconfig 只是可复现起点。
- 编译不发起包安装、不修改 shell、不自动提交。
- 基础依赖下载是显式 `lab fetch`；可选游戏和 DiffTest REF 依然是外部项目，需自行阅读
  各自 Makefile/README，不要假设构建整棵树都已经离线化。

## 多架构工具入口

`tools/architectures.py` 集中描述上游五种 NEMU ISA 的 Kconfig 符号、AM 目录、目标 ABI
和工具链名称。`lab.py` 与 `clangd.py` 都读取 `nemu/.config`，避免脚本各自维护不同选择。
`tools/export.py` 把当前源文件导出为独立单提交仓库，构建工具不再混入上游历史。
本文 RV32 调用链作为默认示例，切换方式见 [架构选择](architectures.md)。
