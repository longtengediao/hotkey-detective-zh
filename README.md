# 热键侦探（Hotkey Detective）

> 排查"我的全局热键到底被谁抢走了"的 Windows 小工具

![界面截图](docs/screenshot.png)

按下任意全局热键，热键侦探会立刻告诉你：**是哪个进程**注册并占用了它。

本项目基于 [ITachiLab/hotkey-detective](https://github.com/ITachiLab/hotkey-detective) 二次开发，在其基础上修复了若干影响检测能力的问题，并增加了**简体中文界面**。

## 功能特性

- 🔍 **精确定位热键归属**：按下热键即显示占用进程的完整路径
- 🖥 **x64 + x86 双架构支持**：64 位主程序内置 32 位辅助进程，32 位软件的热键也能检测
- 🌐 **中英双语界面**：菜单栏一键切换，选择结果写入注册表、下次启动自动生效
- 🪟 **支持 Win 键修饰符**：可识别并显示 `Win + Shift + S` 这类组合
- 🛡 **跨权限检测**：以管理员身份运行后，普通权限进程（如资源管理器、QQ 音乐）的热键也能收到
- ⚡ **轻量免安装**：单目录绿色软件，解压即用

## 下载与使用

1. 前往 [Releases](../../releases) 页面下载最新压缩包并解压
2. **右键 `Hotkey Detective.exe` → 以管理员身份运行**（必须，否则无法注入大多数进程）
3. 保持程序在后台，**在任意界面按下你想排查的热键**
4. 表格中出现一行记录：`热键组合` + `进程路径`，路径指向的就是"凶手"

> 💡 不要在热键侦探自己的窗口里按被测热键 —— 全局热键会被其宿主直接消费掉，那是正常现象，表格里会以带进程路径的形式显示。

### 切换语言

点击窗口顶部菜单栏的 **语言 / Language**，选择 `中文（简体）` 或 `English`。当前语言带 ✓ 标记，选择结果保存在：

```text
HKEY_CURRENT_USER\Software\HotkeyDetective\Language
```

## 工作原理

1. 主程序通过 `SetWindowsHookEx` 把 hook DLL（`hook64.dll` / `hook32.dll`）注入到系统中所有 GUI 进程
2. 各进程收到 `WM_HOTKEY` / `WM_SETHOTKEY` 相关消息时，DLL 通过共享内存 + 注册消息把热键数据和窗口句柄转发给主程序
3. 主程序反查窗口所属进程路径，显示在表格中

## 已知限制

以下情况**任何同类工具**都无法检测，属于原理性限制：

- **防注入软件**：典型如**钉钉等阿里系软件**，自带反注入保护（内核层面拒绝外部 DLL 进入进程，实测远程内存写入均被拒绝），hook DLL 无法注入，其热键自然无法被"听到"。这类软件的热键请直接查看其自身的设置页面
- **非 `RegisterHotKey` 实现的热键**：通过低级键盘钩子（`WH_KEYBOARD_LL`）等方式直接拦截按键的程序，不会产生 `WM_HOTKEY`
- **硬件/驱动层禁用**：如游戏键盘的 Win 键锁定（通常 `Fn + Win` 解锁），按键根本不会进入系统

## 自行构建

要求：Windows 10/11、Visual Studio 2022+（含 C++ 桌面开发负载）、CMake 3.17+

```cmd
scripts\build_all.bat
```

一条命令完成 x64 + x86 编译并组装 `dist\` 发行目录。详细说明见 [docs/BUILD_AND_RUN.md](docs/BUILD_AND_RUN.md)。

发布目录结构（主程序按相对路径 `x86\HkdHelper32.exe` 查找 32 位辅助进程）：

```text
dist\
├── Hotkey Detective.exe   # 64 位主程序
├── hook64.dll             # 64 位钩子 DLL
└── x86\
    ├── HkdHelper32.exe    # 32 位辅助进程
    └── hook32.dll         # 32 位钩子 DLL
```

## 与上游版本的差异

- 新增简体中文界面（菜单栏语言切换 + 注册表记忆）
- 修复 UIPI 导致以管理员运行时**收不到普通权限进程热键**的问题（`ChangeWindowMessageFilterEx`）
- 修复 Win 键不被识别为修饰键、扩展键名称显示空白的问题
- 允许注入 `explorer.exe`（可检测 `Win+Shift+S` 等系统热键）
- 新增 32 位辅助进程构建与打包
- 新增启动时广播唤醒，加速全局钩子的惰性注入

## 常见问题

**Q: 表格里什么都没有？**
确认以管理员身份运行；确认按的是真正的全局热键（程序在后台也能触发的那种）。`Ctrl + T` 这类应用内快捷键不属于全局热键，无法检测。

**Q: 用完之后删不掉程序文件？**
hook DLL 会驻留在被注入的进程中直到它们退出。重启资源管理器或重启系统即可删除。

## 致谢

- 上游项目：[ITachiLab/hotkey-detective](https://github.com/ITachiLab/hotkey-detective)（作者 Krzysztof "Itachi" Bąk）

## 许可证

[GNU General Public License v3.0](LICENSE) —— 与上游项目保持一致。
