# 验证记录

## Native SDL 桌面窗口崩溃复查

用户在真实桌面运行 FCEUX 时遇到 SIGSEGV。core 显示崩溃线程是 `SDLTimer`，
调用链包含 `texture_sync` 和 SDL 窗口 surface 操作。上次 dummy 后端的验证不足以覆盖此问题。

修复提供的 native 后端，不修改实验解答：

- 去掉软件 surface 窗口的 OpenGL 标志；初始化及 surface 操作失败时报告具体 SDL 错误。
- 去掉后台绘图定时器，在 `AM_GPU_FBDRAW.sync` 时同步提交一帧，包含零尺寸的 sync-only 写入。
- 由视频线程泵送窗口事件；后台输入线程只消费事件队列。关闭请求交回视频线程执行退出，
  避免工作线程退出触发 SDL 清理与绘图并发。IO 调用和 native yield 都会泵送事件。
- 输入 scancode 进行边界检查，队列满时不覆盖尚未读取的位置。

实际验证：

- 当前 Wayland 桌面后端正常显示 Mario 标题画面，以约 59–60 FPS 运行。
- 用只注入到被测进程的 SDL 按键事件模拟 I/START，画面进入 World 1-1 开始界面；
  不代表人工验证了所有实体按键、声音或长时间游戏。
- Wayland、X11/XWayland、dummy 各提交 240 帧，然后注入 SDL_QUIT，程序均返回 0。
  运行探针断言窗口 surface 操作及事件泵送位于初始化视频的线程，未发现违例。
- native am-tests 的 timer/yield 用例运行后可正常退出；基础 smoke 通过。
- 本地已有 am-kernels 后的 19 个 clangd 代表文件通过；另外单独检查四个修改的 native 文件均通过。
- 独立 PA0 副本中 51 个工具测试通过，包括两个新的无窗口 GPU 回归检查。
  两个新检查对原后端均失败，对修复后后端均通过。

旧记录中的“无窗口运行通过”只描述当时范围，不等于桌面兼容性结论。

## FCEUX 实际 native 构建复查

GCC 16.2.1，保留 AM Makefile 的 `-Wall -Werror`：

- 给包含成员函数的 `FCEUS` 结构体补充 tag，解决 `non-c-typedef-for-linkage`。
- 删除 iNES 加载中计算后没有消费者的局部 MD5 代码，解决 `unused-but-set-variable`；
  `CheckHInfo()` 中用于 ROM 检查的另一份 MD5 计算保持不变。
- native image 编译和链接通过。使用本地已有 Mario ROM，以 SDL dummy 视频/音频后端限时运行 5 秒，
  成功加载 ROM、初始化视频，并连续报告约 62 FPS；最终由测试超时终止，不是游戏自行退出。
  此项不等于人工确认真实窗口、键盘或声音。
- 18 个 clangd 代表文件和 47 个现有工具回归测试通过。
- 新增两个使用真实 Make 参数和宿主 G++ 的定点回归检查，保留 `-Werror`，不依赖游戏 ROM。
  它们覆盖包含 `fceu.h` 的 mapper 和 iNES 加载代码，不再只依赖 clangd 验证 GCC 构建。
  在独立 PA0 副本中共 49 个工具测试全部通过；这两个检查对修复前源码均失败，对修复后源码均通过。
- 没有修改实验留白；ROM、生成资源和构建文件不纳入发布。

## PA0 编辑器复查

在只初始化 NEMU、AM、FCEUX 的 RV32 工作区检查：编译数据库共 258 条，
其中 255 个 C/C++ 和头文件逐个通过 clangd 检查；另外 3 条为汇编，未作 clangd AST 检查。
首次全量检查发现 FCEUX 缺少 `nes/gen/roms.h`；执行自带的 `make ... rom` 后，该文件也通过检查。
没有下载 ROM；空资源列表只用于解析，不能据此声称游戏可运行。

- `./lab clangd --check`：扩展后的 18 个代表文件全部通过。
- `./lab test`：47 个工具回归测试通过。
- `./lab smoke`：NEMU 内置镜像、调试器命令路由、native AM、RV32 AM 构建通过。
- 修复内容：FCEUX native C/C++ 参数、`amdev.h` 直接打开时的上下文、两处提供的 AM 原子交换实现。
- 编辑器移除 `-Werror`，保留警告；实际 Makefile 仍使用原构建规则。实验留白未填入答案。
- 初次获取的 564 个源码/许可文件保持未跟踪，等待学习者按 PA0 手动提交起点。

以下是先前其他架构及后续项目的验证记录，不等于此次重新测试了所有架构。

## 2026-11-28：架构选择与独立基线

本机为 x86_64 Arch Linux。工程测试使用独立的干净导出副本，原工作区仍保留 RV32 配置。
以下“构建通过”只表示工程能够生成对应程序，不表示学生实验已经完成。

| NEMU ISA | 宿主 NEMU 编译 | 内置镜像 | AM/NEMU 镜像 | Navy dummy | clangd 代表文件 |
| --- | --- | --- | --- | --- | --- |
| x86 | 通过 | 原框架 reg_test 断言失败，寄存器实验未做 | 通过 | 通过 | 13/14 无错，nterm 原有窄化错误 |
| mips32 | 通过 | GOOD TRAP | 未装 MIPS 工具链，未验证 | 未验证 | 13/14 无错，nterm 原有窄化错误 |
| riscv32 | 通过 | GOOD TRAP | 通过 | 通过 | 13/14 无错，nterm 原有窄化错误 |
| riscv64 | 通过 | GOOD TRAP | 通过 | 通过 | 13/14 无错，nterm 原有窄化错误 |
| loongarch32r | 通过 | GOOD TRAP | 未装课程专用工具链，未验证 | 未验证 | host-only 5/5 无错；LLVM 不支持客户 ABI |

x86 AM 已修正 Arch binutils 的命名前缀；LoongArch32r 使用系统 Capstone 5 时会明确提示
并显示原始 `.word`，没有假称具备 LoongArch 反汇编器。两项改动同步进入可重现恢复补丁。
MIPS clangd 解析可以使用 Clang 自身的目标支持，不意味着 MIPS GCC/链接器已安装。

- `./lab test`：**44 个**工具回归测试通过。包括架构传播、配置保护、原子数据库更新、
  单提交导出、忽略产物和 bundle 克隆。
- 原工作区 `./lab smoke`：通过 NEMU 内置镜像、调试器路由、native AM 与 RV32 AM 基础构建。
- `./lab clangd --check`：保留 nterm 两处 C++ 窄化初始化错误，返回 1；不是全通过。
- Git 导出验证：源文件含未提交修改；导出与离线克隆只有一个基线提交，不导入上游历史。
- 本轮修改的 NEMU/AM 工程补丁已重新对固定 SHA256 的官方源码包应用并逐文件比较，一致。
- 客户 cpu-tests、表达式和 klib 验收仍对应待完成实验，没有为了测试通过填入答案。

复查命令与环境要求见 [架构选择](architectures.md)、[clangd](clangd.md)、[Arch 环境](arch-linux.md)。
测试日志在 `tests/build/`，作为本机生成物不提交。

---

以下保留最初 RV32 改造的详细记录；它的历史限制由上面的多架构结果更新。

# 验证记录与已知限制

验证日期：**2026-11-27，Asia/Shanghai**。这是一轮当前 Arch 主机的实际编译/执行记录，
不是依赖名称推测，也不是全套 PA 的通过声明。

## 宿主版本

| 组件 | 当前验证版本 |
|---|---|
| 平台 | Arch Linux x86_64 |
| GCC | 16.2.1 |
| glibc | 2.44 |
| GNU make | 4.4.1 |
| Python | 3.14.10 |
| Flex / Bison | 2.7.1 / 3.8.2 |
| Readline / ncurses | 8.3.6 / 6.6 |
| SDL2-compat | 2.32.74 |
| Capstone | 5.0.9 |
| riscv64-linux-gnu-gcc / binutils | 16.2.1 / 2.47 |

确切官方源码 commit 和源码包 SHA256 见根目录 `upstream.lock.json`。

## 正向检查

| 检查 | 实测结果 | 能证明什么 |
|---|---|---|
| `./lab doctor` | 通过 | 所需命令、核心头文件/链接、freestanding RV32 编译探测 |
| `./lab test` | **19 个测试通过** | 工具、源码保护、配置保护、路由与验收逻辑 |
| `./lab smoke`：NEMU | 内置程序 GOOD TRAP | 官方已提供的 4 条内置程序指令正确接通 |
| `./lab smoke`：交互 | help/未知命令/q 正常 | 提供的调试器输入路由可用 |
| `./lab smoke`：native AM | 输出 AM_SMOKE_OK 并正常退出 | Linux native AM 的启动/putch/退出 |
| `./lab smoke`：RV32 AM | ELF、bin 构建成功 | RV32 裸机构建链路，无 glibc ilp32 头依赖 |
| `./lab build nanos-native` | 编译链接成功 | OS 框架可在 native 后端构建；**未宣称执行完成** |
| `./lab build nanos-riscv32` | 编译链接成功 | OS 框架可生成 RV32 镜像；**未宣称用户程序可运行** |
| `./lab build navy-dummy` | 编译链接成功 | 固定 newlib/compiler-rt + RV32 Navy 可生成 ELF |
| `./lab run -- --batch` | 内置镜像正常退出 | CLI 参数透传与实际执行 |
| `pa2-headless` 配置 + smoke | 通过 | 设备构建/初始化与无窗口流程 |
| `pa2` 配置 + SDL dummy 后端 + smoke | 通过 | 图形设备的构建与 SDL 初始化；**不证明图像/按键正确** |

交付时恢复到默认 **pa1** 配置。

还做了源码恢复验证：

1. 用固定 commit 的源码包与工程补丁，在全新临时目录恢复 8 个源包。
2. 逐文件比对恢复结果与交付的学生框架；一致。
3. 在恢复目录**从无 build 产物的状态**重新运行 doctor、smoke、工具测试以及
   Nanos-lite native/RV32、Navy dummy 构建；均通过。
4. 单独实际使用 Python HTTPS 下载固定版本 NEMU、校验 SHA256 并应用补丁；成功。

因此构建成功不依赖之前目录里的旧目标文件；恢复方法也不只是文档上的命令。

## 反向检查：留白必须真的失败

| 检查 | 当前结果 | 原因 |
|---|---|---|
| `./lab check pa1.expr` | 返回 1 | token/求值未实现，公开表达式测试失败或在 TODO 停止 |
| `./lab check pa2.klib` | 返回 1 | 直接链接学生 klib，遇到 Not implemented |
| `./lab check pa2.cpu --case dummy` | 返回 1 | 真正执行客户镜像，遇到尚未实现的指令；不是只启动 monitor |
| `./lab check pa2.cpu` | 返回 1，35 个用例失败 | 完整公开 CPU 测试确实执行；当前未实现指令的学习起点不会被误报为通过 |
| `./lab check pa4.preempt` | 返回 2 | 只给手工验收标准，不假装自动通过 |
| 已有配置下 `./lab configure pa2` | 返回 1 | 没有 --force 就保护原配置 |

这正是当前学习起点的预期。不能为了让所有检查变绿而把实验答案填进去，
也不能把返回 1 的实验验收当成环境没配好。

工具测试还专门验证了一个容易忽略的误判：**交互 monitor 因 EOF/q 退出的 0 返回码不能代表
客户程序执行成功**。CPU 验收强制批处理并检查 GOOD TRAP；空测试集、BAD TRAP 也不会通过。

本轮详细检查日志保留在 `tests/build/validation-*.log`，汇总为 `tests/build/validation.json`。
这些是本机可再生物，按设计不进入 Git。

## 没有验证 / 没有实现

- 完整 RV32IM、CSR/异常、DiffTest、IOE、klib 的实验答案。
- Nanos-lite 的装载、系统调用、文件系统、进程与内存管理。
- 真正的分页隔离、抢占调度、用户栈/内核栈切换。
- 真实桌面的图像、键盘、声音；PAL/FCEUX/ONS 等游戏的完整运行。
- 其他 ISA、其他宿主发行版或未来 Arch 软件版本。
- RT-Thread、额外参考模拟器、外部游戏源码与商业资源。

newlib 为历史第三方代码，编译仍会显示部分旧式声明警告；例外仅作用于 newlib，
不代表这些 POSIX 接口已由教学 OS 全部实现。

如果需要“全实验完成后的参考实现再挖空”，那是后续独立的一轮大型工作：
必须逐阶段验收 CPU、AM、OS、用户库和应用，不能从当前框架通过推导出已经做完。

## 2026-11-28：分阶段自学工作区

新副本的 PA0 只有 nemu、abstract-machine、fceux-am。实际按 1.1、3.3 的命令从新建仓库下载后续项目，并校验锁定归档；Navy 的 newlib/compiler-rt 随快照获取。

- PA0：doctor、smoke、44 个工具测试通过；clangd 抽查 9/9 无错误。
- PA1：实际获取 am-kernels，仍未出现 Nanos/Navy；clangd 10/10 无错误。
- PA3 两次下载之间：Nanos 依赖 Navy 的 ELF/libc 头，clangd 暂缓该 guest 目标，已有文件 10/10 无错误。
- PA3 获取两者后：44 个工具测试通过；默认 RV32 Nanos 和 Navy dummy 可编译；clangd 13/14 无错误，保留 nterm 原来的两处 C++ 窄化诊断。
- 对已获取的 am-kernels 文件加入临时修改后重复 init，修改未被覆盖；验证后恢复测试文件。
- 整个配置、编译、烟测、clangd 和初始化过程未增加 Git 提交。NEMU 规则中不再有跟踪调用。
- 从官方固定归档重新恢复 NEMU、应用补丁后，所有已跟踪源码逐文件一致，确认不会重新带回跟踪调用。
- 讲义的本地资源/链接检查通过，搜索索引重新生成；生成脚本重复运行结果一致。

实验算法、客户机程序的实际运行、图形输入与游戏仍按各节自行实现和验收。上述编译检查不代表完成 PA3。

## PA0 独立项目获取

从不含项目源码的主框架新建副本，按讲义 0.6 节实际执行：

- 刚克隆时，六个实验项目目录均不存在。
- `bash init.sh nemu` 从独立发布仓库下载、校验并只安装 NEMU。
- `bash init.sh abstract-machine` 获取 AM 和配套 FCEUX-AM；三个归档逐文件与发布基线一致。
- 临时修改 NEMU 源文件和配置后重复初始化，修改完整保留，不再下载。
- 首次配置 RV32 后，依赖检查、46 个工具测试和基础设施 smoke 通过。
- clangd 生成 69 条编译命令，9/9 个代表文件无错误。
- 配置、构建与初始化未产生自动 Git 提交，后续三个项目始终没有出现。
- 按讲义手动保存 PA0 基线，新增 564 个源码与许可文件；未提交构建输出或 `.config`。

三个发布仓库各只有一个框架基线提交，未导入上游提交历史；原有实验留白和许可均保留。

## Make 入口与讲义编译命令

- 根目录默认目标通过递归 Make 构建 NEMU；`make help` 显式显示工具帮助。
- 当前学习副本中，`make -nB`、`make -C nemu -nB` 和 `make -nB build`
  均展开 29 条相同的编译命令并显示链接命令；实际 `make -j4` 成功。
- 修复 NEMU 在解析 include 前确定自身目录的问题，直接进入 NEMU 时无需预先导出环境变量。
- 在不含项目源码的新临时副本中，按 PA0 顺序获取三个项目，配置 RV32，验证上述三个
  dry-run 入口、实际构建、57 项工具测试及基础设施 smoke 均通过。
- 编译数据库保留编译器入口的名称，不将 `g++` 等包装器软链接解析成 `ccache`；增加回归测试。
- 用原始锁定上游归档应用兼容补丁，可准确重建修复后的 NEMU Makefile。
- 学习副本原有 `.config` 与编辑器设置逐字未变；没有自动获取后续项目或填写实验答案。

`-n` 仍会执行递归 Make 和 Makefile 解析阶段的必要操作，不能理解为对任意项目完全无副作用。
上述检查仅验证工程入口和基础设施，不代表完成 CPU、AM 或 OS 实验。

## 可独立选择的实验测试

- 新增 `./lab check --list`、可重复 `--case`、执行限时和 JSON 报告；列表不构建或获取项目。
- 在当前 PA1.4 学习代码的隔离副本中，调试器 7 项公开检查通过；表达式、监视点、
  klib 与 CPU 中尚未完成的功能明确失败，失败不阻止其它选中用例。
- 完整工程工具回归 71 项通过，包含独立选择、非法选择、失败继续、超时、报告、
  可选用例、设备前提、目录名称唯一和只完成 strlen 时的隔离测试。
- klib 公开断言用受控宿主服务验证预期；ELF/FS 夹具的正向输入通过，故意省略 BSS
  清零或文件偏移推进时，对应断言失败。夹具实现仅在临时目录中使用，不作为实验源码提供。
- AM 的 yield/kcontext/switch 探针使用已提供的 native 后端验证自身逻辑；
  五项客户机 AM 探针均可构建，但当前未完成的客户机实现不能据此判定通过。
- 分页隔离、抢占、图形/键盘/音频及完整系统调用/应用行为仍标记 MANUAL，未宣称完成自动验收。
- 只新增驱动、工具入口与说明；不补写实验算法、不重新配置 ISA、不引入后续项目到学习目录。

## 测试输入与失败结果日志

- 结果日志与终端列出实际输入；断言失败时显示预期和实际值。编译/链接输出与原始运行输出分别保存为 `.build.log`、`.raw.log`，JSON 增加对应路径和逐项输入。
- 分词、表达式、调试器、klib、AM 和 Nanos 探针在调用被测代码前记录输入，崩溃与超时保留该输入；CPU 客户程序记录当前测试源码并沿用 GOOD TRAP 判据。
- 新增回归覆盖正常输入可见、失败的预期/实际、编译输出分离、崩溃/超时保留输入、100 个输入完整保留和 monitor 标准输入记录。
- 在当前学习代码的隔离副本中，调试器 7 项检查通过；未完成的词法分析与表达式求值明确失败，结果中包含具体输入和 success 状态。
- klib、ELF 与 FS 的公开断言通过临时夹具验证；故意遗漏 BSS 清零、文件偏移推进时，对应字节值明确报错。夹具不进入实验实现。
- AM 的 yield/kcontext/switch 探针在已提供的 native 后端验证；不据此宣称学生客户机实现或 Nanos 调度通过。
- 讲义生成器重复运行无差异；16 页共 37 处功能说明后直接提供命令，PA0 页面也补充独立检查。人工项目保持 MANUAL。
