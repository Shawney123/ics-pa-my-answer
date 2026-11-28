# Arch Linux 环境与兼容性

## 安装依赖：由你执行，不由脚本提权

当前主机已具备并通过依赖探测。对于新的 Arch x86_64 主机，可以先审阅以下包清单：

```bash
sudo pacman -Syu --needed base-devel git python gdb readline ncurses \
  sdl2-compat capstone pkgconf riscv64-linux-gnu-gcc riscv64-linux-gnu-binutils
```

这是一次完整系统更新加依赖安装，请自己决定何时执行；不要在 Arch 上只执行 `pacman -Sy` 后局部升级。
`base-devel` 提供 make、GCC、flex、bison、patch 等开发工具；Arch 不使用 Debian 的 `*-dev` 包名。
`SDL2` 使用系统 `sdl2-compat`，不是把应用直接迁到 SDL3 API。

可选：`ccache`、`tmux`、`man-db`、`man-pages`、`riscv64-linux-gnu-gdb`。
默认不依赖 LLVM；反汇编使用系统 Capstone。

验证：

```bash
./lab doctor
./lab smoke
./lab test
```

`doctor` 检查命令、Readline/ncurses/Capstone 的头文件和链接，以及 freestanding RV32 编译能力。
它不证明桌面设备正常、不代替实验测试，也不安装任何软件。

## 已处理的问题

### 1. RV64 Linux 工具链与 RV32 裸机程序

Arch 的 `riscv64-linux-gnu-gcc` 可以生成 `-march=rv32im_zicsr -mabi=ilp32` 的裸机代码，
但系统交叉 glibc 不一定包含 RV32 multilib。直接使用 hosted 模式会出现：

```text
fatal error: gnu/stubs-ilp32.h: No such file or directory
```

处理方式是**明确裸机环境**：

- AM 的 RISC-V C 编译使用 `-ffreestanding`，使编译器的标准整数头走 freestanding 路径。
- AM 的 compiler-rt 子集只需要 `CHAR_BIT`；freestanding 下用编译器定义，避免 hosted `limits.h`
  间接引入 glibc。没有伪造空的 glibc ABI 头文件。
- Navy 静态链接自带 newlib，而不是宿主交叉 glibc。
- Navy 的 RV32 编译选用 `rv32im_zicsr/ilp32`，不要求学习框架支持浮点指令。
- 工具链前缀允许 `CROSS_COMPILE` 覆盖；换工具链之后请清理对应 `build/` 再构建。

验证编译：

```bash
./lab build am-riscv32
./lab build navy-dummy
./lab build nanos-riscv32
```

这些程序此时能**编译**，但并不表示能在尚未实现的 CPU/klib/OS 上正常运行。

### 2. 新 GCC 与历史源码

- NEMU 宿主 C 工具明确使用 GNU11，避免依赖 GCC 新版默认语言标准。
- Kconfig 的两个 Bison 输出使用 GNU make grouped target，防止并行构建重复生成。
- Readline 前显式包含 `stdio.h`。
- native AM 的 `_GNU_SOURCE` 使用条件定义，避免与 `sdl2-config` 选项重复且触发 `-Werror`。
- **仅对第三方 newlib**将隐式函数声明的错误降为警告。这是兼容其旧 BSD/POSIX 源码的局部例外，
  不是全工程关闭 `-Werror`，也不是宣称所有被归档的 POSIX 功能都可用于教学 OS。
  这些历史警告仍然可见；勿把这个选项复制到自己的代码。

### 3. Capstone 与隐藏网络依赖

原 NEMU 在构建中尝试从 SSH 拉 Capstone。默认路径现在通过 `pkg-config` 获取系统头文件，
运行时加载系统 `libcapstone.so`，不需 GitHub SSH key。
Navy 的 newlib 和 compiler-rt 已固定版本，在 3.3 节获取 Navy 时一并取回；缺失时给出显式 `lab fetch` 提示，
不在解析 Makefile 时悄悄拉仓库。

系统 Capstone 使用所选 ISA；x86/MIPS/RV32/RV64 的宿主构建已验证。LoongArch32r 在系统 Capstone 5 下显示明确标注的原始指令字；这不等于反汇编器已支持其指令集。
保留的 `USE_SYSTEM_CAPSTONE=0` 为上游自带依赖路径，需要自行准备其工具依赖，不是默认路线。

### 4. 环境变量与 zsh

不再把绝对路径写进 `~/.zshrc` 或 `~/.bashrc`。
日常用 `lab` 无需设置环境。讲义原始命令可配合：

```bash
eval "$(./lab env)"
make -C nemu menuconfig
```

工程可以在普通、无空格的目录间移动；移动后重新执行上面的 `eval`。
现有 GNU make 的上游规则仍不全面支持路径中的空格，不要将工程移到含空格的路径。
不要用 root 做实验。

## 桌面与无桌面

- PA1：`./lab configure pa1 --force`，不初始化设备。
- PA2 无桌面：`./lab configure pa2-headless --force`，保留设备路径，关闭窗口、音频和磁盘。
- PA2 真实桌面：`./lab configure pa2 --force`，开启 SDL 图形窗口，音频/磁盘默认仍关闭。

`--force` 是替换已有配置的显式确认；首次配置不需要。
只有确认自己没有需要保留的配置时才使用。

`SDL_VIDEODRIVER=dummy` 仅能检验 SDL 初始化链路，**不能检验图像、真实键盘或声音**。
显示异常时先在真实桌面运行讲义 1.1 的 `am-tests ARCH=native mainargs=k run`；
输入法、Wayland/X11、SDL2-compat 等问题应与学生尚未实现的 NEMU 设备代码分开排查。

当前验证环境的确切版本见 `verification.md`。Arch 是滚动发行版；换一台主机或升级后请重跑检查，
不要把本轮通过理解为对未来所有版本的保证。

## VS Code 编辑器

工程提供工作区级 clangd 配置，运行 `./lab clangd` 后重新加载 VS Code 窗口。
宿主 NEMU 和客户机 AM/Navy 使用不同参数，不需要配置一份混杂的全局 includePath。
详见 [clangd 配置与诊断说明](clangd.md)。

## 自选 ISA

`lab` 不再固定 RV32。`./lab arch` 显示当前 NEMU 配置，`./lab menuconfig` 保留原来的选择界面。
`./lab doctor` 与通用 AM/Navy 构建均跟随当前 ISA。x86 AM 默认使用 Arch 无前缀的系统 binutils。
MIPS32 与 LoongArch32r 的客户交叉工具链需另行准备；NEMU 本身可使用宿主 GCC 编译。
详见 [架构选择与兼容边界](architectures.md)。
