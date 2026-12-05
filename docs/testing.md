# 边做边测

测试入口是 `./lab check`。先列出用例，再选择刚完成的功能，不必等整个 PA 写完。

```bash
./lab check --list
./lab check pa1.debugger --list
./lab check pa1.debugger --case si
./lab check pa1.debugger --case si --case si-args
./lab check pa1.debugger              # 该阶段的默认用例，逐项运行并汇总
make check STAGE=pa1.debugger CASE=si
make check STAGE=pa1.debugger LIST=1
```

`--case` 可重复。选中的用例失败不会阻止其它选中用例运行；不会运行未选中的相邻练习。
`--list` 不编译、不下载、不生成报告。源码按讲义手动获取，架构沿用当前 `nemu/.config`；
测试不会重配架构、修改实验代码或自动 Git 提交。

## 按功能选择

| 阅读位置 | 命令示例 | 检查边界 |
| --- | --- | --- |
| PA0 | `./lab check pa0 --case nemu` | 内置程序；不代表完整 ISA |
| PA0 | `./lab check pa0 --case native` | native TRM，独立于客户机 CPU |
| 1.3 | `./lab check pa1.debugger --case q` | 输入 q 后正常返回；不修改退出实现 |
| 1.4 | `./lab check pa1.debugger --case si` | 缺省一步、指定步数；CPU 为可观察的测试替身 |
| 1.4 | `./lab check pa1.debugger --case si-args` | 非法数字、多余参数、负数、溢出不执行指令 |
| 1.4 | `./lab check pa1.debugger --case info-r` | 实际 cmd_info 调用寄存器显示；不依赖显示实现 |
| 1.4 | `./lab check pa1.debugger --case registers` | 启动实际 NEMU 检查寄存器名称和数值 |
| 1.4 | `./lab check pa1.debugger --case x` | 真实 cmd_x 读取两个已知内存字；只有地址字面量，不依赖表达式算法 |
| 1.4 | `./lab check pa1.debugger --case x-args` | 缺失及非法参数；测试内存服务禁止越界 |
| 1.5 | `./lab check pa1.expr --case lexer` | 直接调用真实 make_token，不调用 expr |
| 1.5 | `./lab check pa1.expr --case number` | 常量求值；不检查运算符 |
| 1.5 | `./lab check pa1.expr --case add-sub` | 加减及左结合 |
| 1.5 | `./lab check pa1.expr --case mul-div` | 乘除及左结合 |
| 1.5 | `./lab check pa1.expr --case precedence --case parentheses` | 优先级、嵌套括号 |
| 1.5 | `./lab check pa1.expr --case invalid --case divide-zero` | 非法输入应通过 success 报告失败；崩溃不算通过 |
| 1.5 | `./lab check pa1.expr --case overflow --case random` | 所选 word_t 宽度；100 个固定种子公开算术样例 |
| 1.5 | `./lab check pa1.expr --case p` | 实际 monitor 的 p 命令；需要算术表达式已完成 |
| 1.6 | `./lab check pa1.watchpoints --case hex` | 十六进制；其它表达式扩展可分别选择 register/dereference/logic |
| 1.6 | `./lab check pa1.watchpoints --case lifecycle` | w/info w/d 接线；初始池编号 0 |
| 1.6 | `./lab check pa1.watchpoints --case pool` | 32 个槽位耗尽和释放后复用 |
| 1.6 | `./lab check pa1.watchpoints --case trigger` | 监视 PC，在内置程序结束前停止 c；需打印监视点、old/new 或旧/新值 |
| 2.1–2.2 | `./lab check pa2.cpu --case dummy` | 独立 CPU 客户程序；`--list` 列出已获取的 cpu-tests |
| 2.3–2.4 | `./lab check pa2.klib --case strlen` | 真实 klib 单函数，可逐个选择 memcpy/memmove/strcmp 等 |
| 2.3–2.4 | `./lab check pa2.klib --case sprintf` | 格式化支持 s/d/u/c/%%、返回长度；函数自身调用的 klib 仍需完成 |
| 2.5 | `./lab check pa2.ioe --case timer` | 在 NEMU 上检查实际计时；需要已实现 CPU/TRM 和启用时钟设备 |
| 2.5 | `./lab check pa2.ioe --case gpu-config` | 只检查 GPU 配置接口，不代表像素、显示或同步正确 |
| 3.2 | `./lab check pa3.cte --case yield` | 三次 EVENT_YIELD 往返；需要异常指令和 AM CTE |
| 3.2/4.1 | `./lab check pa3.cte --case kcontext` | 新 Context 入口和参数，不依赖 Nanos 调度器 |
| 3.3 | `./lab check pa3.loader --case segments` | 直接调用真实 loader，用测试文件服务装载两个 ELF 段，不依赖学生 FS/syscall |
| 3.3 | `./lab check pa3.loader --case bss --case entry` | 独立检查段尾清零和返回入口 |
| 3.4 | `./lab check pa3.fs --case read` | 真实 fs.c + 两个小文件的测试 ramdisk，不依赖 loader/设备/学生 klib |
| 3.4 | `./lab check pa3.fs --case eof --case seek` | EOF、SEEK_SET/CUR/END |
| 3.4 | `./lab check pa3.fs --case offsets --case write` | 不同文件偏移、重新打开、写入后读取；不要求同一文件重复打开有独立 fd |
| 4.1 | `./lab check pa4.context --case switch` | AM 两个上下文轮流 yield、入口参数和局部状态；不代表 Nanos 调度完成 |

表达式驱动替换 NEMU 的宿主 main，链接你刚构建的实际目标文件，沿用真实链接库及选定架构。
调试器命令驱动只替换 CPU 执行、寄存器显示、内存和地址字面量服务，被测 handler 是你的实现。
因此 `info-r` 通过说明分派正确，`registers` 才检查实际显示；`x` 通过不代表完整表达式求值已经通过。

klib 驱动禁用编译器 builtin，并丢弃未引用的函数段；验证 memcpy 时不会借助学生 strcmp 来比较。
它不链接测试用参考实现。源码仍需能编译；所选函数主动调用的其它函数仍然是它的依赖。
`snprintf` 和逻辑短路 `short-circuit` 标为 OPTIONAL，默认整组跳过，显式 `--case` 可以运行。

Nanos 宿主探针复制当前实现到构建目录，配套公开的小文件/ELF 夹具，使用真实 Nanos/AM 头文件。
FS 接口约定与讲义相同：fs_open/read/write/lseek/close。未实现的接口可能表现为链接错误。
loader 探针目前限 x86_64 宿主，使用 ELF64 和受控的宿主缓冲区，只验证不启用 HAS_VME 的段装载逻辑；
客户机 ELF32、用户程序执行和分页装载仍需集成验收。

## 结果、日志和失败定位

```bash
./lab check pa1.expr --case number --timeout 5 --json tests/build/expr-result.json
```

| 状态 | 含义 |
| --- | --- |
| PASS | 所选公开断言全部通过，不代表覆盖所有输入或完成整个阶段 |
| FAIL | 断言、退出状态或输出不符，或执行超时；未实现函数正常会失败 |
| ERROR | 源码未获取、缺配置/工具、编译链接失败或测试入口不支持当前构建；先看具体日志，不能算通过 |
| MANUAL | 给出这个子功能的独立验收步骤，没有自动判定结果 |

退出码：0 表示所有选中的自动检查通过；1 表示至少一项 FAIL；2 表示有 ERROR/MANUAL 或选择不合法。
混合结果优先返回 1。命令参数的 argparse 用法错误同样返回 2。
终端和结果日志都会列出实际测试输入；失败时在对应输入下显示“预期”和“实际”。
例如表达式测试会列出每个表达式，随机测试会列出全部 100 个输入；监视器测试记录送入的命令序列。
函数崩溃或执行超时时，也保留进入被测函数前记录的输入与预期。
字符串和内存内容按十六进制字节显示，包含 `00` 终止符或补零字节。

每项有三份独立日志，位于 `tests/build/acceptance/<阶段>/`：

- `<用例>.log`：用于阅读的结果，只含输入、检查状态及失败时的预期/实际。
- `<用例>.build.log`：编译、链接及构建参数的完整诊断；构建失败时先查看这一份。
- `<用例>.raw.log`：完整运行输出，保留 NEMU 提示、断言和崩溃线索。

```text
FAIL  number: 整数常量

[FAIL] 输入 1:
  42
  预期: success=true, value=0x0000002a
  实际: 0；success=false
```

上面是尚未实现求值时的一种失败示例。JSON 保留原有状态、耗时与日志路径，
额外包含 `build_log`、`raw_log` 和 `inputs`（输入、预期、实际与逐项状态）。
同一次运行复用构建产物时，后续用例的编译日志可能为空；先前的构建输出保存在发起构建的用例下。
执行限时默认 15 秒，可通过 `--timeout` 调整；构建另有至少 180 秒的限时。
CPU 客户程序同样使用这三份日志；结果日志记录当前测试程序源码作为输入，必须批处理退出并明确 HIT GOOD TRAP。

## 保留的人工与集成验收

`./lab check --list` 同时列出可独立选择的 MANUAL 项。真实键盘/画面/音频、独立 REF 的 DiffTest、
系统调用与应用执行、NDL/miniSDL、Nanos 调度器、分页隔离、brk 和抢占等仍需按列出的步骤验收。
这些项目不会因源码可编译或存在某个函数名就显示 PASS；自动探针也不会将 native 成功当作 NEMU 成功。

`./lab test` 检查的是测试工具本身的回归，包括单项选择、失败继续、超时、报告和隔离；
`./lab smoke` 检查框架基础设施。两者都不能替代 `./lab check` 对你实验代码的断言。
公开测试仍不完备。请补充自己的边界用例，并阅读失败日志；不要针对公开输入硬编码答案。
