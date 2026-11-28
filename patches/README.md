# 工程补丁，不是解答补丁

这些补丁对应 `upstream.lock.json` 固定的源码包，供 `lab fetch` 恢复**缺失**目录时使用。
已取好的源码已经包含这些改造，不要再手动应用一次。

- `nemu.patch`：调试器职责拆分、保留实验 handler/lexer/evaluator 留白、配置预设、系统 Capstone、宿主构建修复。
- `abstract-machine.patch`：freestanding RV32、native 宏定义兼容、工具链前缀配置、Arch x86 无前缀 binutils 和明确的源码跟踪。
- `am-kernels.patch`：cpu-tests 使用批处理、将 FAIL 传播到 make 退出状态；保留原测试源码。
- `nanos-lite.patch`：初始 ramdisk 构建目录和跟踪规则，不实现 OS 功能。
- `navy-apps.patch`：显式依赖、RV32 编译目标与跟踪规则，不实现用户库。
- `newlib.patch`：仅第三方历史源码的警告兼容。
- `fceux-am.patch`：仅跟踪规则，不附 ROM。
- compiler-rt 的源码无需补丁。

这里不会随学生实验进度自动更新；不要把自己写的答案打入本目录。
