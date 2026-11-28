# VS Code / clangd

工程提供工作区配置，使用系统 `/usr/bin/clangd` 与
`llvm-vs-code-extensions.vscode-clangd` 扩展。Arch 上 clangd 由 `clang` 软件包提供；
当前主机已安装。只关闭微软 C/C++ 扩展重复的 IntelliSense，不关闭 clangd 的诊断。

## 开始与刷新

```bash
./lab configure pa1 --isa riscv32  # 首次可换成其他 ISA；已有配置就跳过
./lab clangd                      # 或 make clangd
./lab clangd --check              # 真实 clangd 检查代表文件；源码错误会返回非零
```

VS Code 首次执行 **Developer: Reload Window**，之后通常只需
**clangd: Restart language server**。首次后台索引可能需要一些时间。

切换 menuconfig、增删源文件、修改 Makefile 或移动工程目录后重新生成数据库。
`nemu/.config` 是架构来源，生成器不会更换配置。缺少 `autoconf.h` 时，首次执行 configure；
已有配置可用 `make -C nemu menuconfig` 生成头文件，不要强制覆盖自己的配置。

## 参数如何跟随架构

| 代码 | 编译参数来源 |
| --- | --- |
| NEMU，包括所有客户 ISA 的实现 | 当前配置对应的宿主 GCC 参数；NEMU 本身不是交叉编译 |
| native AM 源文件 | 宿主 GCC、SDL2、native Context；自定义 main 按 freestanding 解析 |
| AM/klib、Nanos、am-tests/cpu-tests | 当前 ISA 的 `ARCH=<ISA>-nemu`，包括 ARCH_H 与客户 ABI |
| Navy 及 nterm/nwm 的依赖 | 当前 `ISA`，使用 Navy 自带 newlib，不混入宿主 glibc |
| AM 共享头文件 | 确定的客户编译条目，避免误借 native Context |
| tests 下的公开宿主驱动 | 分别继承 NEMU 或 native AM 参数 |

生成器读取串行 `make -Bn --print-directory` 输出，保留 `-I`、`-D`、语言标准和递归构建目录。
CPU 测试通过内存中的 Makefile 提取规则，不运行上游会重置测试结果的 runner。
客户条目把驱动改成 Clang，并加入所选 ISA 的 Clang `--target`；宿主条目保留实际驱动。
这避免把 RV32 当成其编译器名称里的 RV64，也避免向宿主 GCC 传递它不理解的 Clang 目标参数。
此数据库专用于编辑器；真正编译仍使用原 Makefile/GCC。

`.clangd` 只保留通用规则：数据库定位、过滤 GCC 专用优化选项、native AM 的入口语义、
单独打开 Context 头文件时补充 `stdint.h`。架构参数没有再写死在 YAML 里。
`.vscode/settings.json` 中 `--query-driver` 只信任 `/usr/bin/gcc,/usr/bin/g++`，
不用宽泛通配符执行工作区里的任意驱动。

Make 解析中的 `$(shell ...)` 仍可能创建 build 目录；这些已知目标不会下载代码、运行客户程序、
实际链接或填实验答案。全部提取成功后才原子替换 `compile_commands.json`，失败保留旧数据库。
数据库包含本机绝对路径，已被 Git 忽略；另一台主机克隆后应自己生成，不手工编辑。

## 检查范围和真实诊断

2026-11-28 在 clangd 23.1.5 上检查，见 [验证记录](verification.md)。
`./lab clangd --check` 中 nterm 的 `src/main.cpp:33` 有两处运行时 `int` 到 `int16_t`
的 C++ 窄化初始化；这是上游源码问题，不是 includePath，保留真实诊断，整体返回 1。
日志在 `tests/build/clangd/`。`--tweaks=none` 只用于检查器，排除 clangd 自己的实验性重构动作自检，
不屏蔽语法/类型诊断，也没有在 VS Code 里关闭重构功能。

已知边界：

- LLVM 不提供课程 LoongArch32r ABI。`./lab clangd --host-only` 可生成其 NEMU/native AM 参数；
  客户代码用课程 GCC 检查，不能把 LoongArch64 参数当成同一架构。
- 当前 PA 配置未启用的设备文件没有完整 `CONFIG_*` 宏。学到 IOE 后启用对应设备再重新生成。
- `.S` 文件用交叉汇编器/Make 验证，clangd 不提供汇编 AST。
- 非 NEMU 平台和额外下载的可选应用没有全部纳入生成器。原来的 Make ARCH/ISA 选择仍可使用。
- 待实现代码的真实语法、类型、返回值错误仍然报告。

排查时查看 VS Code “输出 → clangd”，确认加载的是当前工程的数据库。

## 分阶段工作区

PA0 只生成 NEMU、AM 和宿主用例的命令。am-kernels 在 1.1 获取后、Nanos/Navy 在 3.3 获取后，再运行 `./lab clangd` 扩展数据库。生成器跳过未引入的项目，不会自动下载；重新生成不会覆盖 NEMU 配置。

3.3 节中 Nanos 的客户机源码依赖 Navy 的 ELF/libc 头文件。只取回 Nanos 时暂缓索引该目标；继续按本节获取 Navy 后再生成，即可索引两者。不会借用错误的宿主头文件消除诊断。
