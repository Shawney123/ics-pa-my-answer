# 来源、固定版本与恢复

## 官方来源

- 讲义：本地相邻 `ics-pa-gitbook/ics2026`，阅读 PA0–PA4 的主题、获取代码说明与 ISA API。
- 课程框架：NJU-ProjectN/ics-pa 的 `2026` 分支。
- NEMU、Abstract-Machine、Navy-apps：按该分支的 `init.sh` 使用 `ics2024`。
- AM-kernels、Nanos-lite、FCEUX-AM：按其 `init.sh` 使用 `ics2021`。
- Navy 的 newlib-navy 与 compiler-rt：额外固定其具体 commit。

**2026 是课程版本，不意味着每个子项目都存在或使用同名 2026 分支。**
完整 40 位 commit、归档 SHA256、路径和源仓库都在根目录 `upstream.lock.json`。
`ref=HEAD` 只记录获取时的来源标识；实际下载始终使用 lock 内固定 commit，不会跟着 HEAD 漂移。

原始 Git clone 在本网络间歇失败，因此部分源码通过 GitHub 官方 codeload 归档取得。
本轮又下载了固定 commit 的归档，逐文件校验导入源码后再修改，避免分支移动造成版本不确定。
没有从第三方答案仓库取得代码。

## 一棵可以自己跟踪的工作区

独立发布仓库从干净基线开始，后续只记录自学框架维护，未导入上游提交、作者历史或嵌套 `.git`。
每个项目的来源仍记录在 lock 文件、许可证和文件头中。主仓库不内置实验项目源码，PA0 按步骤从各自的独立仓库获取。
源码下载后作为普通目录保存在工作区，可以手动添加到自己的实验分支；无需初始化子模块，构建也不会自动制造提交。

本机旧课程仓库的 Git 元数据在切换时单独备份在工作区外，未推到 GitHub。
讲义的 2026 版本现已改编为个人自学路线，保留原署名和 CC BY-NC-SA 3.0 CN 许可，并发布在独立的 ics-pa-gitbook 仓库。后续用自己的实验分支记录每一步。`./lab export DEST --bundle FILE`
可从当前源码生成另一份单提交仓库；导出不改变源仓库。

## 显式恢复缺失源码

刚克隆主仓库时没有实验项目目录。PA0 分别初始化 nemu 和 abstract-machine，后者同时获取 fceux-am；1.1 节获取 am-kernels，3.3 节获取 Nanos/Navy。六个项目均有独立发布仓库，各从一个基础提交开始，已包含兼容补丁；lock 的 upstream 字段保存官方来源。下载无需上游历史。按阶段执行：

```bash
./lab fetch nemu
./lab fetch abstract-machine  # 同时检查 fceux-am
./lab fetch am-kernels
./lab fetch nanos-lite
./lab fetch navy-apps         # 同时检查 newlib/compiler-rt
./lab fetch newlib
./lab fetch compiler-rt
```

也保留 `bash init.sh nemu` 等讲义兼容入口。

下载流程：固定 commit 的 HTTPS 归档 → SHA256 → 安全解包 → 仅对未应用补丁的官方归档应用工程补丁 → 临时目录安装。
只恢复**不存在**的目录，不会重置已存在目录，也不会抹掉学生已写代码。
校验、解包或补丁失败时，不会把半成品放进最终目录。

注意：不要为了“恢复环境”删除自己有修改的目录；先自行备份或使用 Git。
fetch 不是修复已有目录的 reset 命令，也不会替你更新版本。

`patches/` 是当前**学生框架相对固定上游源码的工程补丁**，不含未来你完成的实验。
不要在做完实验后把自己的解答重新打进这些补丁，否则它就不再是无答案框架。

## 版权与资源

各项目仍遵循自己的上游许可证和文件头：例如 NEMU 的 Mulan PSL v2、AM 与 AM-kernels 的
LICENSE、FCEUX 的 COPYING、compiler-rt 的许可证文件，以及 newlib 各源码头的授权说明。
工程整理不意味着把这些项目统一换了许可证。讲义本身的署名与授权也未更改。

没有下载或重新分发《仙剑奇侠传》、ONS 游戏或商业 FC 游戏资源。
需要这些扩展时，阅读各应用 README，使用有权使用的数据，并遵守其源码与资源各自的授权。

## 不在默认兼容性承诺之内

未安装工具链的客户架构、RT-Thread、Spike/QEMU REF、BusyBox、ONScripter、PAL 外部代码以及游戏资源，
不属于本轮已验证的基础包。部分可选项目仍保留原 Makefile 的下载方式，可能要求 SSH 或额外工具。
使用这些路径前先阅读源码；不能把核心工作流的 HTTPS/离线特性扩张为整棵上游应用生态的承诺。
